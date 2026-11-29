#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *ui_screen_prov_init(void);
void ui_screen_prov_update_status(const char *status_text);

#ifdef __cplusplus
}
#endif
