#include <fcntl.h>
#include <string.h>
#include <sys/errno.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/param.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_sccb_i2c.h"
#include "esp_sccb_intf.h"
#include "esp_video_init.h"
#include "video.h"

static const char *TAG = "video";

// OV5647 SCCB handle used to widen on-sensor AE hysteresis past the ±8%
// window the managed sensor driver writes. The sensor's hunting response to
// that narrow band made luminance visibly pulse under high-contrast scenes.
#define OV5647_SCCB_ADDR 0x36
#define OV5647_SCCB_FREQ_HZ 400000
#define OV5647_AE_HYST_NUM_LOW 7   // BPT = target * 7/10
#define OV5647_AE_HYST_NUM_HIGH 13 // WPT = target * 13/10
#define OV5647_AE_HYST_DEN 10
// Gain ceiling (register pair 0x3a18/0x3a19). Sensor default is 0x03FF (~64x)
// which enables a digital-gain multiplier stage; that stage produces discrete
// ~2x jumps as AE steps in/out of it, appearing as square-wave luminance.
// 0x01FF (~32x) stays entirely in the analog-gain range.
#define OV5647_MAX_GAIN_HI 0x01
#define OV5647_MAX_GAIN_LO 0xFF

static i2c_master_bus_handle_t s_i2c_bus = NULL;
static esp_sccb_io_handle_t s_sensor_sccb = NULL;

static esp_err_t ensure_sensor_sccb(void) {
  if (s_sensor_sccb)
    return ESP_OK;
  if (!s_i2c_bus)
    return ESP_ERR_INVALID_STATE;
  sccb_i2c_config_t cfg = {
      .dev_addr_length = I2C_ADDR_BIT_LEN_7,
      .device_address = OV5647_SCCB_ADDR,
      .scl_speed_hz = OV5647_SCCB_FREQ_HZ,
      .addr_bits_width = 16,
      .val_bits_width = 8,
  };
  return sccb_new_i2c_io(s_i2c_bus, &cfg, &s_sensor_sccb);
}

#define MAX_BUFFER_COUNT 6
#define MIN_BUFFER_COUNT 2
// QR decoding runs asynchronously on Core 1, so the video callback only handles
// PPA preview scaling and queue dispatch. 12KB provides ample headroom while
// reclaiming 20KB of internal SRAM.
#define VIDEO_TASK_STACK_SIZE (12 * 1024)
#define VIDEO_TASK_PRIORITY 3

typedef enum {
  VIDEO_TASK_DELETE = BIT(0),
  VIDEO_TASK_DELETE_DONE = BIT(1),
} video_event_id_t;

typedef struct {
  uint8_t *camera_buffer[MAX_BUFFER_COUNT];
  size_t camera_buf_size;
  uint32_t camera_buf_hes;
  uint32_t camera_buf_ves;
  struct v4l2_buffer v4l2_buf;
  video_fmt_t camera_pix_fmt;
  uint8_t camera_mem_mode;
  int video_fd;
  app_video_frame_operation_cb_t frame_cb;
  TaskHandle_t task_handle;
  EventGroupHandle_t event_group;
  bool stopping;
} app_video_t;

static const esp_video_init_csi_config_t s_csi_config = {
    .sccb_config = {.init_sccb = true,
                    .i2c_config = {.port = 0,
                                   .scl_pin = BSP_CAM_I2C_SCL,
                                   .sda_pin = BSP_CAM_I2C_SDA},
                    .freq = 400000},
    .reset_pin = -1,
    .pwdn_pin = -1,
};

#if BSP_CAM_HAS_MOTOR && CONFIG_ESP_VIDEO_ENABLE_CAMERA_MOTOR_CONTROLLER
static const esp_video_init_cam_motor_config_t s_cam_motor_config = {
    .sccb_config = {.init_sccb = true,
                    .i2c_config = {.port = 0,
                                   .scl_pin = BSP_CAM_I2C_SCL,
                                   .sda_pin = BSP_CAM_I2C_SDA},
                    .freq = 100000},
    .reset_pin = -1,
    .pwdn_pin = -1,
    .signal_pin = -1,
};
#endif

static const esp_video_init_config_t s_cam_config = {
    .csi = &s_csi_config,
#if BSP_CAM_HAS_MOTOR && CONFIG_ESP_VIDEO_ENABLE_CAMERA_MOTOR_CONTROLLER
    .cam_motor = &s_cam_motor_config,
#endif
};

static app_video_t app_video = {.video_fd = -1};
static bool s_initialized = false;

static esp_err_t stream_start(int fd);
static esp_err_t stream_stop(int fd);
static void stream_task(void *arg);
static void reset_video_runtime_state(void);

esp_err_t app_video_main(i2c_master_bus_handle_t i2c_bus_handle) {
  if (s_initialized) {
    ESP_LOGW(TAG, "Already initialized");
    return ESP_OK;
  }

  esp_err_t ret;

  s_i2c_bus = i2c_bus_handle;

  if (i2c_bus_handle) {
    static esp_video_init_csi_config_t csi_config;
    static esp_video_init_config_t cam_config;
    csi_config = s_csi_config;
    csi_config.sccb_config.init_sccb = false;
    csi_config.sccb_config.i2c_handle = i2c_bus_handle;

    cam_config = (esp_video_init_config_t){
        .csi = &csi_config,
    };

#if BSP_CAM_HAS_MOTOR && CONFIG_ESP_VIDEO_ENABLE_CAMERA_MOTOR_CONTROLLER
    static esp_video_init_cam_motor_config_t cam_motor_config;
    cam_motor_config = s_cam_motor_config;
    cam_motor_config.sccb_config.init_sccb = false;
    cam_motor_config.sccb_config.i2c_handle = i2c_bus_handle;
    cam_config.cam_motor = &cam_motor_config;
#endif

    ret = esp_video_init(&cam_config);
  } else {
    ret = esp_video_init(&s_cam_config);
  }

  if (ret == ESP_OK)
    s_initialized = true;
  return ret;
}

int app_video_open(char *dev, video_fmt_t fmt) {
  struct v4l2_format default_format = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE};
  struct v4l2_capability cap;

  int fd = open(dev, O_RDWR | O_NONBLOCK);
  if (fd < 0) {
    ESP_LOGE(TAG, "Open failed");
    return -1;
  }

  if (ioctl(fd, VIDIOC_QUERYCAP, &cap)) {
    ESP_LOGE(TAG, "QUERYCAP failed");
    goto fail;
  }

  ESP_LOGI(TAG, "Driver: %s, Card: %s", cap.driver, cap.card);

  if (ioctl(fd, VIDIOC_G_FMT, &default_format)) {
    ESP_LOGE(TAG, "G_FMT failed");
    goto fail;
  }

  ESP_LOGI(TAG, "Resolution: %" PRIu32 "x%" PRIu32,
           default_format.fmt.pix.width, default_format.fmt.pix.height);

  app_video.camera_buf_hes = default_format.fmt.pix.width;
  app_video.camera_buf_ves = default_format.fmt.pix.height;
  app_video.camera_pix_fmt = (video_fmt_t)default_format.fmt.pix.pixelformat;

  if (default_format.fmt.pix.pixelformat != fmt) {
    struct v4l2_format format = {
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .fmt.pix.width = default_format.fmt.pix.width,
        .fmt.pix.height = default_format.fmt.pix.height,
        .fmt.pix.pixelformat = fmt,
    };
    if (ioctl(fd, VIDIOC_S_FMT, &format)) {
      ESP_LOGE(TAG, "S_FMT failed");
      goto fail;
    }
    app_video.camera_pix_fmt = fmt;
  }

#if CONFIG_ENABLE_CAM_SENSOR_PIC_VFLIP || CONFIG_ENABLE_CAM_SENSOR_PIC_HFLIP
  struct v4l2_ext_controls controls = {.ctrl_class = V4L2_CTRL_CLASS_USER,
                                       .count = 1};
  struct v4l2_ext_control control[1];
  controls.controls = control;
#endif

#if CONFIG_ENABLE_CAM_SENSOR_PIC_VFLIP
  control[0].id = V4L2_CID_VFLIP;
  control[0].value = 1;
  if (ioctl(fd, VIDIOC_S_EXT_CTRLS, &controls))
    ESP_LOGW(TAG, "VFLIP failed");
#endif

#if CONFIG_ENABLE_CAM_SENSOR_PIC_HFLIP
  control[0].id = V4L2_CID_HFLIP;
  control[0].value = 1;
  if (ioctl(fd, VIDIOC_S_EXT_CTRLS, &controls))
    ESP_LOGW(TAG, "HFLIP failed");
#endif

  app_video.video_fd = fd;
  app_video.frame_cb = NULL;
  app_video.stopping = false;

  return fd;

fail:
  close(fd);
  reset_video_runtime_state();
  return -1;
}

esp_err_t app_video_set_bufs(int fd, uint32_t fb_num, const void **fb) {
  if (fb_num > MAX_BUFFER_COUNT || fb_num < MIN_BUFFER_COUNT) {
    ESP_LOGE(TAG, "Invalid buffer count: %" PRIu32, fb_num);
    return ESP_FAIL;
  }

  struct v4l2_requestbuffers req = {
      .count = fb_num,
      .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
      .memory = fb ? V4L2_MEMORY_USERPTR : V4L2_MEMORY_MMAP,
  };
  app_video.camera_mem_mode = req.memory;

  if (ioctl(fd, VIDIOC_REQBUFS, &req)) {
    ESP_LOGE(TAG, "REQBUFS failed");
    goto fail;
  }

  for (int i = 0; i < fb_num; i++) {
    struct v4l2_buffer buf = {
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .memory = req.memory,
        .index = i,
    };

    if (ioctl(fd, VIDIOC_QUERYBUF, &buf)) {
      ESP_LOGE(TAG, "QUERYBUF failed");
      goto fail;
    }

    if (req.memory == V4L2_MEMORY_MMAP) {
      app_video.camera_buffer[i] =
          mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
               buf.m.offset);
      if (app_video.camera_buffer[i] == MAP_FAILED) {
        ESP_LOGE(TAG, "mmap failed: %s", strerror(errno));
        goto fail;
      }
    } else {
      if (!fb[i]) {
        ESP_LOGE(TAG, "NULL buffer");
        goto fail;
      }
      buf.m.userptr = (unsigned long)fb[i];
      app_video.camera_buffer[i] = (uint8_t *)fb[i];
    }

    app_video.camera_buf_size = buf.length;

    if (ioctl(fd, VIDIOC_QBUF, &buf)) {
      ESP_LOGE(TAG, "QBUF failed");
      goto fail;
    }
  }

  return ESP_OK;

fail:
  if (req.memory == V4L2_MEMORY_MMAP) {
    for (int i = 0; i < MAX_BUFFER_COUNT; i++) {
      if (app_video.camera_buffer[i] &&
          app_video.camera_buffer[i] != MAP_FAILED) {
        munmap(app_video.camera_buffer[i], app_video.camera_buf_size);
        app_video.camera_buffer[i] = NULL;
      }
    }
  }
  close(fd);
  reset_video_runtime_state();
  return ESP_FAIL;
}

esp_err_t app_video_get_bufs(int fb_num, void **fb) {
  if (fb_num > MAX_BUFFER_COUNT || fb_num < MIN_BUFFER_COUNT) {
    ESP_LOGE(TAG, "Invalid buffer count");
    return ESP_FAIL;
  }

  for (int i = 0; i < fb_num; i++) {
    if (!app_video.camera_buffer[i]) {
      ESP_LOGE(TAG, "NULL buffer at %d", i);
      return ESP_FAIL;
    }
    fb[i] = app_video.camera_buffer[i];
  }
  return ESP_OK;
}

uint32_t app_video_get_buf_size(void) {
  uint32_t pixels = app_video.camera_buf_hes * app_video.camera_buf_ves;
  switch (app_video.camera_pix_fmt) {
  case APP_VIDEO_FMT_YUV420:
    return (pixels * 3) / 2;
  case APP_VIDEO_FMT_GREY:
  case APP_VIDEO_FMT_RAW8:
    return pixels;
  case APP_VIDEO_FMT_RGB565:
  case APP_VIDEO_FMT_YUV422:
    return pixels * 2;
  case APP_VIDEO_FMT_RGB888:
    return pixels * 3;
  default:
    return pixels * (APP_VIDEO_FMT == APP_VIDEO_FMT_RGB565 ? 2 : 3);
  }
}

esp_err_t app_video_get_format(video_fmt_t *fmt) {
  if (!fmt || app_video.video_fd < 0)
    return ESP_FAIL;
  *fmt = app_video.camera_pix_fmt;
  return ESP_OK;
}

esp_err_t app_video_get_resolution(uint32_t *width, uint32_t *height) {
  if (!width || !height)
    return ESP_FAIL;
  *width = app_video.camera_buf_hes;
  *height = app_video.camera_buf_ves;
  return ESP_OK;
}

static esp_err_t receive_frame(int fd) {
  memset(&app_video.v4l2_buf, 0, sizeof(app_video.v4l2_buf));
  app_video.v4l2_buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  app_video.v4l2_buf.memory = app_video.camera_mem_mode;

  if (ioctl(fd, VIDIOC_DQBUF, &app_video.v4l2_buf)) {
    if (errno == EAGAIN || errno == EWOULDBLOCK)
      return ESP_ERR_TIMEOUT;
    ESP_LOGE(TAG, "DQBUF failed");
    return ESP_FAIL;
  }
  return ESP_OK;
}

static void process_frame(void) {
  if (app_video.stopping || !app_video.frame_cb)
    return;

  uint8_t idx = app_video.v4l2_buf.index;
  if (idx >= MAX_BUFFER_COUNT) {
    ESP_LOGE(TAG, "Buffer index %u out of range", idx);
    return;
  }
  if (!app_video.camera_buffer[idx]) {
    ESP_LOGW(TAG, "Dropping frame from empty buffer %u", idx);
    return;
  }

  app_video.v4l2_buf.m.userptr = (unsigned long)app_video.camera_buffer[idx];
  app_video.v4l2_buf.length = app_video.camera_buf_size;

  app_video.frame_cb(app_video.camera_buffer[idx], idx,
                     app_video.camera_buf_hes, app_video.camera_buf_ves,
                     app_video.camera_buf_size);
}

static esp_err_t release_frame(int fd) {
  if (ioctl(fd, VIDIOC_QBUF, &app_video.v4l2_buf)) {
    ESP_LOGE(TAG, "QBUF failed");
    return ESP_FAIL;
  }
  return ESP_OK;
}

static esp_err_t stream_start(int fd) {
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  if (ioctl(fd, VIDIOC_STREAMON, &type)) {
    ESP_LOGE(TAG, "STREAMON failed: %s", strerror(errno));
    return ESP_FAIL;
  }
  ESP_LOGI(TAG, "Stream started");
  return ESP_OK;
}

static esp_err_t stream_stop(int fd) {
  int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
  ioctl(fd, VIDIOC_STREAMOFF, &type);
  if (app_video.event_group)
    xEventGroupSetBits(app_video.event_group, VIDEO_TASK_DELETE_DONE);
  ESP_LOGI(TAG, "Stream stopped");
  return ESP_OK;
}

static void stream_task(void *arg) {
  int fd = app_video.video_fd;
  if (stream_start(fd) != ESP_OK) {
    if (app_video.event_group)
      xEventGroupSetBits(app_video.event_group, VIDEO_TASK_DELETE_DONE);
    app_video.stopping = false;
    app_video.task_handle = NULL;
    vTaskDelete(NULL);
    return;
  }

  while (1) {
    if (xEventGroupGetBits(app_video.event_group) & VIDEO_TASK_DELETE)
      break;

    esp_err_t frame_err = receive_frame(fd);
    if (frame_err == ESP_ERR_TIMEOUT) {
      vTaskDelay(pdMS_TO_TICKS(2));
      continue;
    }
    if (frame_err != ESP_OK)
      break;

    if (app_video.v4l2_buf.flags & V4L2_BUF_FLAG_DONE)
      process_frame();

    if (release_frame(fd) != ESP_OK)
      break;
  }

  stream_stop(fd);
  app_video.stopping = false;
  app_video.task_handle = NULL;
  vTaskDelete(NULL);
}

esp_err_t app_video_stream_task_start(int fd, int core_id) {
  if (!app_video.event_group)
    app_video.event_group = xEventGroupCreate();
  if (!app_video.event_group) {
    ESP_LOGE(TAG, "Failed to create video event group");
    return ESP_FAIL;
  }
  xEventGroupClearBits(app_video.event_group,
                       VIDEO_TASK_DELETE | VIDEO_TASK_DELETE_DONE);

  if (app_video.task_handle) {
    ESP_LOGW(TAG, "Video stream task already running");
    return ESP_ERR_INVALID_STATE;
  }

  app_video.video_fd = fd;
  app_video.stopping = false;

  if (xTaskCreatePinnedToCore(stream_task, "video_stream",
                              VIDEO_TASK_STACK_SIZE, NULL, VIDEO_TASK_PRIORITY,
                              &app_video.task_handle, core_id) != pdPASS) {
    ESP_LOGE(TAG, "Task create failed");
    app_video.video_fd = -1;
    app_video.stopping = false;
    return ESP_FAIL;
  }
  return ESP_OK;
}

esp_err_t app_video_stream_task_stop(int fd) {
  app_video.stopping = true;
  app_video.frame_cb = NULL;
  if (!app_video.event_group)
    return ESP_OK;
  xEventGroupSetBits(app_video.event_group, VIDEO_TASK_DELETE);
  if (!app_video.task_handle)
    xEventGroupSetBits(app_video.event_group, VIDEO_TASK_DELETE_DONE);
  if (fd >= 0) {
    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(fd, VIDIOC_STREAMOFF, &type);
  }
  return ESP_OK;
}

static void reset_video_runtime_state(void) {
  memset(&app_video, 0, sizeof(app_video));
  app_video.video_fd = -1;
}

esp_err_t
app_video_register_frame_operation_cb(app_video_frame_operation_cb_t cb) {
  if (app_video.stopping && cb) {
    ESP_LOGW(TAG, "Refusing frame callback while video is stopping");
    return ESP_ERR_INVALID_STATE;
  }
  app_video.frame_cb = cb;
  return ESP_OK;
}

esp_err_t app_video_close(int fd) {
  esp_err_t ret = ESP_OK;

  app_video_stream_task_stop(fd);

  if (app_video.event_group) {
    EventBits_t bits = xEventGroupWaitBits(
        app_video.event_group, VIDEO_TASK_DELETE_DONE, pdFALSE, pdFALSE,
        pdMS_TO_TICKS(2000));
    if (!(bits & VIDEO_TASK_DELETE_DONE)) {
      ESP_LOGE(TAG, "Timed out waiting for video stream task to stop");
      ret = ESP_ERR_TIMEOUT;
      if (app_video.task_handle) {
        ESP_LOGW(TAG, "Force deleting stuck video stream task");
        vTaskDelete(app_video.task_handle);
        app_video.task_handle = NULL;
      }
      xEventGroupSetBits(app_video.event_group, VIDEO_TASK_DELETE_DONE);
    }
  }

  if (fd >= 0) {
    // Release mmap'd buffers before closing FD
    if (app_video.camera_mem_mode == V4L2_MEMORY_MMAP) {
      for (int i = 0; i < MAX_BUFFER_COUNT; i++) {
        if (app_video.camera_buffer[i] &&
            app_video.camera_buffer[i] != MAP_FAILED) {
          munmap(app_video.camera_buffer[i], app_video.camera_buf_size);
          app_video.camera_buffer[i] = NULL;
        }
      }
    }

    // Explicitly release V4L2 buffers
    struct v4l2_requestbuffers req = {
        .count = 0,
        .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
        .memory = app_video.camera_mem_mode,
    };
    ioctl(fd, VIDIOC_REQBUFS, &req);

    if (close(fd)) {
      ESP_LOGE(TAG, "Close failed: %s", strerror(errno));
      ret = ESP_FAIL;
    }
  }

  // Ensure OV5647 enters software standby when closed (boards without PWDN pin).
  if (s_sensor_sccb) {
    (void)esp_sccb_transmit_reg_a16v8(s_sensor_sccb, 0x0100, 0x00);
  }

  if (app_video.event_group) {
    vEventGroupDelete(app_video.event_group);
    app_video.event_group = NULL;
  }

  reset_video_runtime_state();

  return ret;
}

esp_err_t app_video_set_ae_target(int fd, uint32_t level) {
  (void)fd;
  // Bypass V4L2_CID_EXPOSURE: the OV5647 driver's ov5647_set_AE_target() writes
  // a ±8% stable band, which causes AE to hunt on small luma shifts under
  // high-contrast scenes. Write the same target registers here with ±20%.
  if (ensure_sensor_sccb() != ESP_OK) {
    ESP_LOGW(TAG, "Set AE target: SCCB handle unavailable");
    return ESP_FAIL;
  }
  if (level == 0)
    level = 1;
  if (level > 255)
    level = 255;
  uint32_t low = (level * OV5647_AE_HYST_NUM_LOW) / OV5647_AE_HYST_DEN;
  uint32_t high = (level * OV5647_AE_HYST_NUM_HIGH) / OV5647_AE_HYST_DEN;
  if (high > 255)
    high = 255;
  uint32_t fast_high = high * 2;
  if (fast_high > 255)
    fast_high = 255;
  uint32_t fast_low = low / 2;

  const struct {
    uint16_t reg;
    uint8_t val;
  } writes[] = {
      {0x3a0f, (uint8_t)high},      // WPT  (stable window high)
      {0x3a10, (uint8_t)low},       // BPT  (stable window low)
      {0x3a1b, (uint8_t)high},      // WPT2
      {0x3a1e, (uint8_t)low},       // BPT2
      {0x3a11, (uint8_t)fast_high}, // VPT  (fast-step high)
      {0x3a1f, (uint8_t)fast_low},  // fast-step low
      {0x3a18, OV5647_MAX_GAIN_HI}, // AE gain ceiling high
      {0x3a19, OV5647_MAX_GAIN_LO}, // AE gain ceiling low
  };
  for (size_t i = 0; i < sizeof(writes) / sizeof(writes[0]); i++) {
    if (esp_sccb_transmit_reg_a16v8(s_sensor_sccb, writes[i].reg,
                                    writes[i].val) != ESP_OK) {
      ESP_LOGW(TAG, "Set AE target: SCCB write to 0x%04x failed",
               writes[i].reg);
      return ESP_FAIL;
    }
  }
  return ESP_OK;
}

esp_err_t app_video_set_focus(int fd, uint32_t position) {
  struct v4l2_ext_controls controls = {.ctrl_class = V4L2_CTRL_CLASS_CAMERA,
                                       .count = 1};
  struct v4l2_ext_control control = {.id = V4L2_CID_FOCUS_ABSOLUTE,
                                     .value = position};
  controls.controls = &control;
  if (ioctl(fd, VIDIOC_S_EXT_CTRLS, &controls)) {
    ESP_LOGW(TAG, "Set focus position failed");
    return ESP_FAIL;
  }
  return ESP_OK;
}

bool app_video_has_focus_motor(int fd) {
  struct v4l2_query_ext_ctrl qctrl = {.id = V4L2_CID_FOCUS_ABSOLUTE};
  return (ioctl(fd, VIDIOC_QUERY_EXT_CTRL, &qctrl) == 0);
}

esp_err_t app_video_deinit(void) {
  if (!s_initialized) {
    ESP_LOGW(TAG, "Not initialized");
    return ESP_OK;
  }

  if (s_sensor_sccb) {
    esp_sccb_del_i2c_io(s_sensor_sccb);
    s_sensor_sccb = NULL;
  }
  s_i2c_bus = NULL;

  esp_err_t ret = esp_video_deinit();
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Deinit failed: %s", esp_err_to_name(ret));
    return ESP_FAIL;
  }

  s_initialized = false;
  return ESP_OK;
}
