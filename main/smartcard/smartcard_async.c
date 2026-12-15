#include "smartcard/smartcard_async.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i18n/i18n.h"
#include "lvgl.h"
#include "smartcard/smartcard_transport.h"

static const char *TAG = "smartcard_async";

typedef struct {
  smartcard_async_config_t cfg;
  bool with_caps;
  bool running;
  bool done;
  bool aborted;
  smartcard_satochip_stage_t last_stage;
  lv_obj_t *progress_dialog;
  lv_timer_t *poll_timer;
} smartcard_async_state_t;

static smartcard_async_state_t s_state = {0};

static const char *default_stage_text(smartcard_satochip_stage_t stage) {
  switch (stage) {
  case SMARTCARD_SATOCHIP_STAGE_WAITING_CARD:
    return i18n_tr_or("sign.connect_satochip", "Connect Satochip");
  case SMARTCARD_SATOCHIP_STAGE_CARD_DETECTED:
  case SMARTCARD_SATOCHIP_STAGE_SIGNING:
    return i18n_tr_or("sign.reading_card", "Reading card...");
  default:
    return NULL;
  }
}

static void cleanup_ui(void) {
  if (s_state.poll_timer) {
    lv_timer_del(s_state.poll_timer);
    s_state.poll_timer = NULL;
  }
  if (s_state.progress_dialog) {
    lv_obj_del(s_state.progress_dialog);
    s_state.progress_dialog = NULL;
  }
}

static void cancel_btn_cb(void *user_data) {
  (void)user_data;
  smartcard_transport_request_cancel();
}

static void worker_task(void *arg) {
  (void)arg;
  const bool with_caps = s_state.with_caps;
  if (s_state.cfg.work_fn) {
    s_state.cfg.work_fn(s_state.cfg.user_data);
  }
  __atomic_store_n(&s_state.done, true, __ATOMIC_RELEASE);
  __atomic_store_n(&s_state.running, false, __ATOMIC_RELEASE);
  if (with_caps) {
    vTaskDeleteWithCaps(NULL);
  } else {
    vTaskDelete(NULL);
  }
}

static void poll_timer_cb(lv_timer_t *timer) {
  (void)timer;

  if (s_state.progress_dialog && !s_state.aborted) {
    smartcard_satochip_stage_t stage = smartcard_satochip_get_stage();
    if (stage != s_state.last_stage) {
      s_state.last_stage = stage;
      const char *msg =
          s_state.cfg.stage_text_fn
              ? s_state.cfg.stage_text_fn(stage, s_state.cfg.user_data)
              : default_stage_text(stage);
      if (msg && msg[0] != '\0') {
        dialog_update_progress(s_state.progress_dialog, msg);
      }
    }
  }

  if (!__atomic_load_n(&s_state.done, __ATOMIC_ACQUIRE)) {
    return;
  }

  cleanup_ui();
  smartcard_satochip_reset_stage();

  const bool aborted = s_state.aborted;
  const bool cancelled = smartcard_transport_is_cancelled();
  if (cancelled) {
    smartcard_transport_clear_cancel();
  }

  smartcard_async_done_fn_t done_fn = s_state.cfg.done_fn;
  void *user_data = s_state.cfg.user_data;
  s_state.with_caps = false;
  s_state.aborted = false;
  memset(&s_state.cfg, 0, sizeof(s_state.cfg));

  if (!aborted && done_fn) {
    done_fn(user_data, cancelled);
  }
}

bool smartcard_async_is_busy(void) {
  return __atomic_load_n(&s_state.running, __ATOMIC_ACQUIRE) ||
         s_state.poll_timer != NULL || s_state.progress_dialog != NULL;
}

bool smartcard_async_start(const smartcard_async_config_t *config) {
  if (!config || !config->work_fn)
    return false;

  if (smartcard_async_is_busy()) {
    dialog_show_error("Smartcard busy", NULL, 1600);
    return false;
  }

  memset(&s_state, 0, sizeof(s_state));
  s_state.cfg = *config;
  if (s_state.cfg.priority == 0)
    s_state.cfg.priority = 4;
  if (s_state.cfg.psram_stack_size == 0)
    s_state.cfg.psram_stack_size = 12288;
  if (s_state.cfg.internal_stack_size == 0)
    s_state.cfg.internal_stack_size = s_state.cfg.psram_stack_size;

  smartcard_transport_clear_cancel();
  smartcard_satochip_reset_stage();
  s_state.last_stage = SMARTCARD_SATOCHIP_STAGE_IDLE;

  s_state.progress_dialog = dialog_show_progress_cancellable(
      s_state.cfg.dialog_title ? s_state.cfg.dialog_title : "Smartcard",
      s_state.cfg.initial_message ? s_state.cfg.initial_message
                                  : "Reading card...",
      s_state.cfg.dialog_style, cancel_btn_cb, NULL);
  lv_refr_now(NULL);

  __atomic_store_n(&s_state.done, false, __ATOMIC_RELEASE);
  __atomic_store_n(&s_state.running, true, __ATOMIC_RELEASE);
  s_state.with_caps = true;

  const char *name =
      s_state.cfg.task_name ? s_state.cfg.task_name : "smartcard_async";
  BaseType_t ok = xTaskCreatePinnedToCoreWithCaps(
      worker_task, name, s_state.cfg.psram_stack_size, NULL,
      s_state.cfg.priority, NULL, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (ok != pdPASS) {
    s_state.with_caps = false;
    ok = xTaskCreatePinnedToCore(worker_task, name,
                                 s_state.cfg.internal_stack_size, NULL,
                                 s_state.cfg.priority, NULL, 1);
  }
  if (ok != pdPASS) {
    ESP_LOGE(TAG, "Failed to start smartcard task '%s'", name);
    const char *err_msg = s_state.cfg.start_failed_message
                              ? s_state.cfg.start_failed_message
                              : "Smartcard task failed to start";
    __atomic_store_n(&s_state.running, false, __ATOMIC_RELEASE);
    s_state.with_caps = false;
    cleanup_ui();
    memset(&s_state.cfg, 0, sizeof(s_state.cfg));
    dialog_show_error(err_msg, NULL, 0);
    return false;
  }

  s_state.poll_timer = lv_timer_create(poll_timer_cb, 20, NULL);
  return true;
}

void smartcard_async_abort(void) {
  if (__atomic_load_n(&s_state.running, __ATOMIC_ACQUIRE)) {
    s_state.aborted = true;
    smartcard_transport_request_cancel();
  }
  cleanup_ui();
}
