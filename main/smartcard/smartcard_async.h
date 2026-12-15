#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smartcard_satochip.h"
#include "ui/dialog.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*smartcard_async_work_fn_t)(void *user_data);
typedef void (*smartcard_async_done_fn_t)(void *user_data, bool cancelled);
typedef const char *(*smartcard_async_stage_text_fn_t)(
    smartcard_satochip_stage_t stage, void *user_data);

typedef struct {
  const char *task_name;
  uint32_t psram_stack_size;
  uint32_t internal_stack_size;
  uint32_t priority;
  const char *dialog_title;
  const char *initial_message;
  dialog_style_t dialog_style;
  const char *start_failed_message;
  smartcard_async_work_fn_t work_fn;
  smartcard_async_done_fn_t done_fn;
  smartcard_async_stage_text_fn_t stage_text_fn;
  void *user_data;
} smartcard_async_config_t;

bool smartcard_async_is_busy(void);
bool smartcard_async_start(const smartcard_async_config_t *config);
void smartcard_async_abort(void);

#ifdef __cplusplus
}
#endif
