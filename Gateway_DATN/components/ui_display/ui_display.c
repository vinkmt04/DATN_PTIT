#include "ui_display.h"
#include "st7789v_driver.h"
#include "xpt2046_driver.h"
#include "ui_theme.h"
#include "ui_screen_idle.h"
#include "ui_screen_dashboard.h"
#include "ui_voice_overlay.h"
#include "ui_screen_splash.h"
#include "ui_screen_prov.h"

#include "sys_core.h"
#include "iot_cloud.h"
#include "gateway_state_manager.h"
#include "thread_commissioner.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include <stdatomic.h>
#include <time.h>

static const char *TAG = "ui_display";

#define UI_BACKLIGHT_NORMAL 40
#define UI_BACKLIGHT_IDLE   10

static SemaphoreHandle_t s_gui_mutex = NULL;
static QueueHandle_t s_ui_event_queue = NULL;
static QueueHandle_t s_ui_discovery_queue = NULL;
static QueueHandle_t s_ui_pair_result_queue = NULL;

static lv_obj_t *s_scr_splash = NULL;
static lv_obj_t *s_scr_idle = NULL;
static lv_obj_t *s_scr_dash = NULL;
static lv_obj_t *s_scr_prov = NULL;
static lv_timer_t *s_toast_hide_timer = NULL;
static lv_timer_t *s_pending_hint_timer = NULL;
static char s_pending_cmd_name[32] = {0};

static volatile bool s_in_splash = true;
static volatile bool s_is_idle = false;
static int64_t s_last_interaction_us = 0;
static esp_lcd_panel_handle_t s_panel_handle = NULL;
static esp_lcd_panel_io_handle_t s_io_handle = NULL;
static ui_display_abort_cb_t s_abort_cb = NULL;
static ui_display_finish_cb_t s_finish_cb = NULL;
static ui_display_wake_cb_t s_wake_cb = NULL;
static lv_disp_drv_t s_disp_drv;

static volatile int64_t s_flush_start_us = 0;
static volatile bool s_flush_in_progress = false;
// UI task owns the request. The DMA callback only timestamps the final strip.
static bool s_voice_frame_pending;
static atomic_bool s_voice_last_strip;
static atomic_uint s_voice_done_us;

static bool notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx) {
    if (atomic_load(&s_voice_last_strip)) {
        atomic_store(&s_voice_last_strip, false);
        atomic_store(&s_voice_done_us, (uint32_t)esp_timer_get_time());
    }
    s_flush_in_progress = false;
    lv_disp_drv_t *disp_driver = (lv_disp_drv_t *)user_ctx;
    lv_disp_flush_ready(disp_driver);
    return false;
}

// Sự kiện bất đồng bộ gửi tới GUI Task
typedef enum {
    UI_EVT_STATE_CHANGED,
    UI_EVT_VOICE_SHOW,
    UI_EVT_VOICE_HIDE,
    UI_EVT_COMMAND_PENDING,
    UI_EVT_COMMAND_DONE,
    UI_EVT_COMMAND_FAILED,
    UI_EVT_CLOUD_SPEAKING,
    UI_EVT_CLOUD_INTERRUPTED,
    UI_EVT_BOOT_PROGRESS,
    UI_EVT_BOOT_FINISH,
} ui_event_type_t;

typedef struct {
    ui_event_type_t type;
    union {
        uint32_t voice_requested_us;
        gateway_device_state_t state;
        struct {
            char cmd_name[32];
            uint32_t latency;
        } cmd;
        struct {
            commissioner_dev_type_t type;
            char name[32];
            char id_str[32];
            int8_t rssi;
        } discovery;
        struct {
            bool success;
            char id_str[32];
        } pair_result;
        struct {
            uint8_t percent;
            char status[64];
        } boot;
    } data;
} ui_event_msg_t;

static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map) {
    esp_lcd_panel_handle_t panel = (esp_lcd_panel_handle_t)drv->user_data;
    if (s_voice_frame_pending && lv_disp_flush_is_last(drv)) {
        s_voice_frame_pending = false;
        atomic_store(&s_voice_last_strip, true);
    }
    s_flush_start_us = esp_timer_get_time();
    s_flush_in_progress = true;
    esp_err_t err = esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, color_map);
    if (err != ESP_OK) {
        s_voice_frame_pending = false;
        atomic_store(&s_voice_last_strip, false);
        s_flush_in_progress = false;
        ESP_LOGE(TAG, "esp_lcd_panel_draw_bitmap failed: %s", esp_err_to_name(err));
        lv_disp_flush_ready(drv);
    }
    // lv_disp_flush_ready() được gọi bất đồng bộ từ callback on_color_trans_done khi SPI DMA truyền xong
}

static void lvgl_wait_cb(lv_disp_drv_t *drv) {
    if (s_flush_in_progress && (esp_timer_get_time() - s_flush_start_us) > 200000LL) {
        ESP_LOGW(TAG, "SPI DMA flush timeout (>200ms) -> forcing lv_disp_flush_ready() recovery");
        s_voice_frame_pending = false;
        atomic_store(&s_voice_last_strip, false);
        s_flush_in_progress = false;
        lv_disp_flush_ready(drv);
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(1));
}

static volatile bool s_waking_up = false;
static volatile bool s_pending_wake_to_dash = false;
static int64_t s_waking_up_since_us = 0;
static volatile uint16_t s_latest_voice_rms = 0;
static volatile bool s_voice_rms_dirty = false;
static int16_t s_last_tx = 0;
static int16_t s_last_ty = 0;
static bool s_last_pressed = false;
static uint8_t s_glitch_hold = 0;

void ui_display_swallow_touch_until_release(void) {
    s_waking_up = true;
    s_waking_up_since_us = esp_timer_get_time();
    s_last_pressed = false;
    s_glitch_hold = 0;
}

static void on_user_interaction(void) {
    s_last_interaction_us = esp_timer_get_time();
}

static void lvgl_touch_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
    if (s_waking_up && (esp_timer_get_time() - s_waking_up_since_us) > 1500000LL) {
        s_waking_up = false;
    }

    int16_t tx = 0, ty = 0;
    bool pressed = xpt2046_read(&tx, &ty);
    if (pressed) {
        on_user_interaction();

        // Đang trong màn hình khởi động (Splash): Nuốt toàn bộ sự kiện chạm
        if (s_in_splash) {
            data->state = LV_INDEV_STATE_REL;
            return;
        }

        if (s_waking_up) {
            // Trong suốt thời gian ngón tay chưa nhấc ra từ cú chạm vừa kích hoạt, báo RELEASED để tránh click nhầm
            data->state = LV_INDEV_STATE_REL;
            return;
        }

        // Nếu màn hình đang ở chế độ chờ (Idle):
        // Cú chạm đầu tiên chỉ dùng để đánh thức và mở Tab Thiết bị qua ui_display_task, nuốt sự kiện để không ấn nhầm nút
        if (s_is_idle && !ui_voice_overlay_is_visible()) {
            s_is_idle = false;
            s_waking_up = true;
            s_waking_up_since_us = esp_timer_get_time();
            s_pending_wake_to_dash = true;
            ESP_LOGI(TAG, "Touch UI: Đánh thức từ Màn hình chờ -> Chờ mở Tab Thiết bị (Nuốt sự kiện chạm)");
            data->state = LV_INDEV_STATE_REL;
            return;
        }

        s_last_tx = tx;
        s_last_ty = ty;
        s_last_pressed = true;
        s_glitch_hold = 0;

        data->state = LV_INDEV_STATE_PR;
        data->point.x = tx;
        data->point.y = ty;
    } else {
        if (s_last_pressed && !s_in_splash && (!s_is_idle || ui_voice_overlay_is_visible()) && !s_waking_up && xpt2046_is_irq_active() && s_glitch_hold < 2) {
            s_glitch_hold++;
            data->state = LV_INDEV_STATE_PR;
            data->point.x = s_last_tx;
            data->point.y = s_last_ty;
        } else {
            s_last_pressed = false;
            s_glitch_hold = 0;
            data->state = LV_INDEV_STATE_REL;
            data->point.x = s_last_tx;
            data->point.y = s_last_ty;
            if (!xpt2046_is_irq_active()) {
                s_waking_up = false; // Chỉ mở khóa khi ngón tay đã nhấc thật khỏi mặt kính
            }
        }
    }
}

static void lv_tick_task(void *arg) {
    (void)arg;
    lv_tick_inc(5); // 5ms tick
}

static void cancel_toast_hide_timer(void) {
    if (s_pending_hint_timer != NULL) {
        lv_timer_del(s_pending_hint_timer);
        s_pending_hint_timer = NULL;
    }
    if (s_toast_hide_timer != NULL) {
        lv_timer_del(s_toast_hide_timer);
        s_toast_hide_timer = NULL;
    }
}

static void pending_hint_timer_cb(lv_timer_t *tmr) {
    s_pending_hint_timer = NULL;
    if (ui_voice_overlay_is_visible()) {
        const char *wait_text = "Đang chờ phản hồi...";
        if (strcmp(s_pending_cmd_name, "bat_den") == 0 ||
            strcmp(s_pending_cmd_name, "tat_den") == 0) {
            wait_text = "Đang chờ đèn phản hồi...";
        } else if (strcmp(s_pending_cmd_name, "bat_cong_tac") == 0 ||
                   strcmp(s_pending_cmd_name, "tat_cong_tac") == 0) {
            wait_text = "Đang chờ công tắc phản hồi...";
        }
        ui_voice_overlay_set_status(wait_text, UI_COLOR_ACCENT_BLUE);
    }
    lv_timer_del(tmr);
}

// Dọn sạch trạng thái chuyển màn hình dở dang của LVGL v8 trước khi nạp màn hình mới.
// Khắc phục lỗi gốc của LVGL v8 (lv_disp.c:233-271): khi lv_scr_load_anim(..., auto_del=false) đang chạy
// mà bị ngắt giữa chừng bởi lv_scr_load() tức thời, LVGL xóa animation nhưng không reset d->prev_scr = NULL,
// khiến lv_indev_read_timer_cb() (lv_indev.c:79) tưởng vẫn đang chuyển cảnh và khóa vĩnh viễn cảm ứng!
static void ui_clear_pending_scr_anim(lv_obj_t *ref_scr) {
    lv_disp_t *d = ref_scr ? lv_obj_get_disp(ref_scr) : lv_disp_get_default();
    if (d == NULL) return;

    if (d->scr_to_load != NULL) {
        lv_anim_del(d->scr_to_load, NULL);
        lv_obj_set_pos(d->scr_to_load, 0, 0);
        lv_obj_remove_local_style_prop(d->scr_to_load, LV_STYLE_OPA, 0);
        d->scr_to_load = NULL;
    }
    if (d->act_scr != NULL) {
        lv_anim_del(d->act_scr, NULL);
        lv_obj_set_pos(d->act_scr, 0, 0);
        lv_obj_remove_local_style_prop(d->act_scr, LV_STYLE_OPA, 0);
    }
    if (d->prev_scr != NULL) {
        lv_anim_del(d->prev_scr, NULL);
        lv_obj_set_pos(d->prev_scr, 0, 0);
        lv_obj_remove_local_style_prop(d->prev_scr, LV_STYLE_OPA, 0);
        if (d->del_prev) {
            lv_obj_del(d->prev_scr);
        }
        d->prev_scr = NULL;
    }
    d->draw_prev_over_act = 0;
    d->del_prev = 0;
}

static void ui_safe_scr_load(lv_obj_t *new_scr) {
    if (new_scr == NULL) return;
    ui_clear_pending_scr_anim(new_scr);
    if (lv_scr_act() != new_scr) {
        lv_scr_load(new_scr);
    } else {
        lv_obj_invalidate(new_scr);
    }
}

static void ui_safe_scr_load_anim(lv_obj_t *new_scr, lv_scr_load_anim_t anim_type, uint32_t time_ms) {
    if (new_scr == NULL) return;
    ui_clear_pending_scr_anim(new_scr);
    if (lv_scr_act() != new_scr) {
        lv_scr_load_anim(new_scr, anim_type, time_ms, 0, false);
    }
}

static void auto_hide_toast_cb(lv_timer_t *tmr) {
    s_toast_hide_timer = NULL;
    ui_voice_overlay_hide();
    if (s_is_idle) {
        st7789v_set_backlight(UI_BACKLIGHT_IDLE);
    }
    lv_timer_del(tmr);
}

static void on_gateway_state_callback(const gateway_device_state_t *new_state) {
    if (!s_ui_event_queue || !new_state) return;
    ui_event_msg_t msg;
    msg.type = UI_EVT_STATE_CHANGED;
    memcpy(&msg.data.state, new_state, sizeof(gateway_device_state_t));
    xQueueSend(s_ui_event_queue, &msg, 0);
}

static void ui_display_task(void *pvParameters) {
    ESP_LOGI(TAG, "GUI Main Task started on Core 0 (Priority 4)");
    gateway_state_register_callback(on_gateway_state_callback);

    // Khoi tao trang thai Dashboard ban dau tu State Manager
    gateway_device_state_t init_state;
    memset(&init_state, 0, sizeof(init_state));
    gateway_state_get(&init_state);
    if (xSemaphoreTake(s_gui_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        ui_screen_dashboard_update_state(&init_state);
        bool init_sensor_ok = init_state.sensor_registered &&
                              init_state.sensor_node_online &&
                              init_state.sensor_valid;
        ui_screen_idle_update_sensors(init_state.temperature, init_state.humidity, init_sensor_ok);
        xSemaphoreGive(s_gui_mutex);
    }

    s_last_interaction_us = esp_timer_get_time();
    int sec_counter = 0;
    uint32_t voice_requested_us = 0, voice_started_us = 0;

    while (1) {
        const uint32_t done_us = atomic_load(&s_voice_done_us);
        if (done_us) {
            atomic_store(&s_voice_done_us, 0);
            ESP_LOGI(TAG, "[VOICE_FRAME] queue_ms=%u render_dma_ms=%u total_ms=%u",
                     (unsigned)((voice_started_us - voice_requested_us) / 1000),
                     (unsigned)((done_us - voice_started_us) / 1000),
                     (unsigned)((done_us - voice_requested_us) / 1000));
        }
        ui_event_msg_t discovery;
        if (s_ui_discovery_queue != NULL &&
            xQueuePeek(s_ui_discovery_queue, &discovery, 0) == pdTRUE &&
            xSemaphoreTake(s_gui_mutex, 0) == pdTRUE) {
            if (xQueueReceive(s_ui_discovery_queue, &discovery, 0) == pdTRUE) {
                st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                if (s_is_idle) {
                    s_is_idle = false;
                    ui_safe_scr_load(s_scr_dash);
                }
                ui_screen_dashboard_on_device_discovered(
                    (commissioner_dev_type_t)discovery.data.discovery.type,
                    discovery.data.discovery.name,
                    discovery.data.discovery.id_str,
                    discovery.data.discovery.rssi);
                s_last_interaction_us = esp_timer_get_time();
            }
            xSemaphoreGive(s_gui_mutex);
        }
        // Pair result is critical: retain it until LVGL lock is available.
        ui_event_msg_t pair_result;
        if (s_ui_pair_result_queue != NULL &&
            xQueuePeek(s_ui_pair_result_queue, &pair_result, 0) == pdTRUE &&
            xSemaphoreTake(s_gui_mutex, 0) == pdTRUE) {
            if (xQueueReceive(s_ui_pair_result_queue, &pair_result, 0) == pdTRUE) {
                ui_screen_dashboard_on_pairing_result(pair_result.data.pair_result.success,
                                                      pair_result.data.pair_result.id_str);
                s_last_interaction_us = esp_timer_get_time();
            }
            xSemaphoreGive(s_gui_mutex);
        }
        // 1. Nhận và xử lý các sự kiện bất đồng bộ từ các module khác
        ui_event_msg_t msg;
        while (xQueueReceive(s_ui_event_queue, &msg, 0) == pdTRUE) {
            if (xSemaphoreTake(s_gui_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                switch (msg.type) {
                    case UI_EVT_STATE_CHANGED: {
                        ui_screen_dashboard_update_state(&msg.data.state);
                        bool idle_sensor_ok = msg.data.state.sensor_registered &&
                                              msg.data.state.sensor_node_online &&
                                              msg.data.state.sensor_valid;
                        ui_screen_idle_update_sensors(msg.data.state.temperature, msg.data.state.humidity, idle_sensor_ok);
                        break;
                    }
                    case UI_EVT_VOICE_SHOW:
                        voice_requested_us = msg.data.voice_requested_us;
                        voice_started_us = (uint32_t)esp_timer_get_time();
                        cancel_toast_hide_timer();
                        st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                        ui_voice_overlay_update_wifi(sys_core_is_wifi_connected());
                        ui_voice_overlay_show();
                        s_voice_frame_pending = true;
                        lv_timer_ready(_lv_disp_get_refr_timer(NULL));
                        break;
                    case UI_EVT_VOICE_HIDE:
                        s_voice_frame_pending = false;
                        cancel_toast_hide_timer();
                        ui_voice_overlay_hide();
                        if (s_is_idle) {
                            st7789v_set_backlight(UI_BACKLIGHT_IDLE);
                        }
                        s_last_interaction_us = esp_timer_get_time();
                        break;
                    case UI_EVT_COMMAND_PENDING: {
                        // Trì hoãn 250ms trước khi hiện "Đang chờ ... phản hồi...":
                        // - Nếu Node ACK nhanh (20-80ms): hủy timer trước khi kịp hiện -> không nháy chữ.
                        // - Nếu gói tin chậm/mất (>250ms): hiện rõ đang chờ Node thay vì kẹt ở "Đang lắng nghe...".
                        cancel_toast_hide_timer();
                        snprintf(s_pending_cmd_name, sizeof(s_pending_cmd_name), "%s", msg.data.cmd.cmd_name);
                        s_pending_hint_timer = lv_timer_create(pending_hint_timer_cb, 250, NULL);
                        s_toast_hide_timer = lv_timer_create(auto_hide_toast_cb, 4500, NULL);
                        s_last_interaction_us = esp_timer_get_time();
                        break;
                    }
                    case UI_EVT_COMMAND_DONE: {
                        cancel_toast_hide_timer();
                        st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                        if (s_is_idle) {
                            s_is_idle = false;
                            ui_safe_scr_load(s_scr_dash);
                        }
                        const char *action_text = "Đã thực hiện";
                        if (strcmp(msg.data.cmd.cmd_name, "bat_den") == 0) {
                            action_text = "Đã bật đèn";
                        } else if (strcmp(msg.data.cmd.cmd_name, "tat_den") == 0) {
                            action_text = "Đã tắt đèn";
                        } else if (strcmp(msg.data.cmd.cmd_name, "bat_cong_tac") == 0) {
                            action_text = "Đã bật công tắc";
                        } else if (strcmp(msg.data.cmd.cmd_name, "tat_cong_tac") == 0) {
                            action_text = "Đã tắt công tắc";
                        }
                        char toast_buf[64];
                        snprintf(toast_buf, sizeof(toast_buf), "%s • %lums (Cục bộ)",
                                 action_text, (unsigned long)msg.data.cmd.latency);
                        ui_voice_overlay_set_status(toast_buf, UI_COLOR_ACCENT_GREEN);
                        s_toast_hide_timer = lv_timer_create(auto_hide_toast_cb, 2000, NULL);
                        s_last_interaction_us = esp_timer_get_time();
                        break;
                    }
                    case UI_EVT_COMMAND_FAILED: {
                        cancel_toast_hide_timer();
                        st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                        const char *fail_text = "Node không phản hồi";
                        if (strcmp(msg.data.cmd.cmd_name, "bat_den") == 0 ||
                            strcmp(msg.data.cmd.cmd_name, "tat_den") == 0) {
                            fail_text = "Đèn không phản hồi";
                        } else if (strcmp(msg.data.cmd.cmd_name, "bat_cong_tac") == 0 ||
                                   strcmp(msg.data.cmd.cmd_name, "tat_cong_tac") == 0) {
                            fail_text = "Công tắc không phản hồi";
                        }
                        ui_voice_overlay_set_status(fail_text, UI_COLOR_ACCENT_ORANGE);
                        s_toast_hide_timer = lv_timer_create(auto_hide_toast_cb, 2500, NULL);
                        s_last_interaction_us = esp_timer_get_time();
                        break;
                    }
                    case UI_EVT_CLOUD_SPEAKING:
                        cancel_toast_hide_timer();
                        st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                        ui_voice_overlay_set_status("Gemini Live đang trả lời...", UI_COLOR_SIRI_PURPLE);
                        ui_voice_overlay_resume_anim();
                        break;
                    case UI_EVT_CLOUD_INTERRUPTED:
                        cancel_toast_hide_timer();
                        if (ui_voice_overlay_is_visible()) {
                            ui_voice_overlay_show_interruption();
                            s_toast_hide_timer = lv_timer_create(auto_hide_toast_cb, 2000, NULL);
                            if (!s_toast_hide_timer) ui_voice_overlay_hide();
                        }
                        s_last_interaction_us = esp_timer_get_time();
                        break;
                    case UI_EVT_BOOT_PROGRESS:
                        ui_screen_splash_set_progress(msg.data.boot.percent, msg.data.boot.status);
                        break;
                    case UI_EVT_BOOT_FINISH:
                        s_in_splash = false;
                        s_last_interaction_us = esp_timer_get_time();
                        if (xpt2046_is_irq_active()) {
                            ui_display_swallow_touch_until_release();
                        }
                        if (sys_core_is_provisioning()) {
                            s_is_idle = false;
                            if (!s_scr_prov) {
                                s_scr_prov = ui_screen_prov_init();
                            }
                            st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                            ui_safe_scr_load_anim(s_scr_prov, LV_SCR_LOAD_ANIM_FADE_ON, 350);
                            ESP_LOGI(TAG, "Boot complete: Entering SoftAP QR Provisioning Screen");
                        } else {
                            s_is_idle = true;
                            ui_safe_scr_load_anim(s_scr_idle, LV_SCR_LOAD_ANIM_FADE_ON, 350);
                            st7789v_set_backlight(UI_BACKLIGHT_IDLE);
                            ESP_LOGI(TAG, "Boot complete: Transitioned to Idle Screen (Ambient Clock)");
                        }
                        break;
                }
                xSemaphoreGive(s_gui_mutex);
            }
        }

        // 2. Xử lý đánh thức Dashboard, RMS sóng âm và chạy LVGL handler dưới s_gui_mutex
        if (xSemaphoreTake(s_gui_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (s_pending_wake_to_dash) {
                s_pending_wake_to_dash = false;
                st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                ui_screen_dashboard_select_tab(0);
                ui_safe_scr_load(s_scr_dash);
                ESP_LOGI(TAG, "Touch UI: Đánh thức từ Màn hình chờ -> Mở Tab Thiết bị");
            }
            if (s_voice_rms_dirty) {
                s_voice_rms_dirty = false;
                ui_voice_overlay_set_rms(s_latest_voice_rms);
            }
            lv_timer_handler();
            xSemaphoreGive(s_gui_mutex);
        }

        // 3. Chu kỳ định kỳ mỗi 1 giây: Cập nhật giờ SNTP, Wi-Fi và kiểm tra Idle Timeout
        sec_counter += 10;
        if (sec_counter >= 1000) {
            sec_counter = 0;

            time_t now;
            struct tm timeinfo;
            time(&now);
            localtime_r(&now, &timeinfo);

            char ssid_str[36];
            char ip_str[24];
            sys_core_get_wifi_ssid(ssid_str, sizeof(ssid_str));
            sys_core_get_ip_str(ip_str, sizeof(ip_str));
            int8_t rssi = sys_core_get_wifi_rssi();
            bool wifi_ok = sys_core_is_wifi_connected();
            bool cloud_ok = iot_cloud_is_connected();
            uint8_t online_nodes = gateway_state_get_active_node_count();
            uint8_t total_nodes = gateway_state_get_registered_node_count();

            if (xSemaphoreTake(s_gui_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                // Cập nhật giờ và thông số mạng
                ui_screen_idle_update_time(&timeinfo);
                ui_screen_idle_update_status(wifi_ok, cloud_ok, online_nodes, total_nodes);
                ui_screen_dashboard_update_time(&timeinfo);
                ui_screen_dashboard_update_network(wifi_ok, ssid_str, ip_str, rssi, cloud_ok);
                ui_voice_overlay_update_wifi(wifi_ok);

                static bool s_was_provisioning = false;
                bool is_prov = sys_core_is_provisioning();
                if (is_prov) {
                    if (!s_scr_prov) {
                        s_scr_prov = ui_screen_prov_init();
                    }
                    if (!s_was_provisioning && !s_in_splash && lv_scr_act() != s_scr_prov) {
                        s_is_idle = false;
                        ui_safe_scr_load(s_scr_prov);
                    }
                    ui_screen_prov_update_status(sys_core_get_prov_status_text());
                    st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                    s_last_interaction_us = esp_timer_get_time();
                } else if (s_was_provisioning) {
                    s_is_idle = false;
                    s_last_interaction_us = esp_timer_get_time();
                    st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
                    ui_safe_scr_load_anim(s_scr_dash, LV_SCR_LOAD_ANIM_FADE_ON, 300);
                    ui_screen_dashboard_select_tab(0);
                    ESP_LOGI(TAG, "Provisioning complete -> Transitioned to Dashboard");
                }
                s_was_provisioning = is_prov;

                // Bảo vệ bất biến cho LVGL input: nếu không còn scr_to_load nhưng prev_scr bị treo khác NULL, gỡ ngay lập tức
                lv_disp_t *def_disp = lv_disp_get_default();
                if (def_disp != NULL && def_disp->prev_scr != NULL && def_disp->scr_to_load == NULL) {
                    ESP_LOGW(TAG, "Recovered orphaned LVGL prev_scr pointer to keep touch input active");
                    def_disp->prev_scr = NULL;
                    def_disp->draw_prev_over_act = 0;
                }

                // Kiểm tra Idle Timeout: 90 giây không chạm và không có voice (bỏ qua khi đang provisioning)
                int64_t now_us = esp_timer_get_time();
                if (!s_in_splash && !s_is_idle && !is_prov && !ui_voice_overlay_is_visible()) {
                    if ((now_us - s_last_interaction_us) > ((int64_t)UI_IDLE_TIMEOUT_SECONDS * 1000000LL)) {
                        s_is_idle = true;
                        ui_safe_scr_load(s_scr_idle);
                        st7789v_set_backlight(UI_BACKLIGHT_IDLE);
                        ESP_LOGI(TAG, "UI: 90s Timeout -> Chuyen sang man hinh Cho (Idle Screen) & Dimming 20%%");
                    }
                }
                xSemaphoreGive(s_gui_mutex);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void ui_display_init(void) {
    ESP_LOGI(TAG, "Initializing UI Display Component (ST7789V 2.8\" + XPT2046 + LVGL v8)...");

    s_gui_mutex = xSemaphoreCreateMutex();
    s_ui_event_queue = xQueueCreate(16, sizeof(ui_event_msg_t));
    s_ui_discovery_queue = xQueueCreate(1, sizeof(ui_event_msg_t));
    s_ui_pair_result_queue = xQueueCreate(1, sizeof(ui_event_msg_t));

    // 1. Khởi tạo LVGL
    lv_init();

    // Lưu ý: ui_font_vn_14 đã được cấu hình .fallback = &lv_font_montserrat_14 trong ui_font_vn_14.c
    // Tuyệt đối không gán ngược lv_font_montserrat_14.fallback = &ui_font_vn_14 vì sẽ tạo vòng lặp vô tận (Circular Fallback)
    // khiến hàm lv_font_get_glyph_dsc treo cứng khi gặp ký tự thiếu (ví dụ '\n'), gây trigger Task Watchdog Timer.
    ((lv_font_t *)&lv_font_montserrat_14)->fallback = NULL;

    // 2. Khởi tạo phần cứng màn hình ST7789V
    esp_err_t ret = st7789v_driver_init(&s_panel_handle, &s_io_handle, notify_lvgl_flush_ready, &s_disp_drv);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize ST7789V driver!");
        return;
    }

    // 3. Khởi tạo cảm ứng XPT2046
    ret = xpt2046_driver_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize XPT2046 driver!");
    }

    // 4. Cấp phát Double Buffer cho LVGL (14 dòng = 8.96KB x 2 = 17.9KB, tối ưu Internal DRAM)
    size_t buf_size = UI_LCD_H_RES * 14 * sizeof(lv_color_t);
    lv_color_t *buf1 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    lv_color_t *buf2 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);

    if (!buf1 || !buf2) {
        ESP_LOGE(TAG, "Failed to allocate 14-line DMA buffers for LVGL! Falling back to 10 lines.");
        if (buf1) free(buf1);
        if (buf2) free(buf2);
        buf_size = UI_LCD_H_RES * 10 * sizeof(lv_color_t);
        buf1 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        buf2 = (lv_color_t *)heap_caps_malloc(buf_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    }

    static lv_disp_draw_buf_t disp_buf;
    lv_disp_draw_buf_init(&disp_buf, buf1, buf2, buf_size / sizeof(lv_color_t));

    // Đăng ký Display Driver với LVGL
    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res = UI_LCD_H_RES;
    s_disp_drv.ver_res = UI_LCD_V_RES;
    s_disp_drv.flush_cb = lvgl_flush_cb;
    s_disp_drv.wait_cb = lvgl_wait_cb;
    s_disp_drv.draw_buf = &disp_buf;
    s_disp_drv.user_data = s_panel_handle;
    lv_disp_drv_register(&s_disp_drv);

    // Đăng ký Touch Input Driver với LVGL
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = lvgl_touch_read_cb;
    indev_drv.scroll_limit = 24;
    indev_drv.long_press_time = 1500; // Nhấn giữ 1.5s để kích hoạt xóa thiết bị
    lv_indev_t *indev = lv_indev_drv_register(&indev_drv);
    if (indev && indev->driver && indev->driver->read_timer) {
        lv_timer_set_period(indev->driver->read_timer, 15);
    }

    // 5. Cấu hình định thời 5ms cho LVGL Tick bằng esp_timer
    const esp_timer_create_args_t periodic_timer_args = {
        .callback = &lv_tick_task,
        .name = "lv_tick_timer"
    };
    esp_timer_handle_t periodic_timer;
    ESP_ERROR_CHECK(esp_timer_create(&periodic_timer_args, &periodic_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(periodic_timer, 5000)); // 5ms

    // 6. Xây dựng giao diện đồ họa (Apple Clean Modern Theme)
    s_scr_splash = ui_screen_splash_init();
    s_scr_idle = ui_screen_idle_init();
    s_scr_dash = ui_screen_dashboard_init();
    s_scr_prov = NULL;
    ui_voice_overlay_init();

    // Splash and normal UI use the same 50% backlight limit.
    lv_scr_load(s_scr_splash);
    st7789v_set_backlight(UI_BACKLIGHT_NORMAL);
    s_in_splash = true;
    s_is_idle = false;

    // Đăng ký callback khi Commissioner phát hiện thiết bị mới hoặc hoàn tất ghép nối
    thread_commissioner_set_discovery_callback(ui_display_notify_discovery);
    thread_commissioner_set_pair_result_callback(ui_display_notify_pair_result);

    // 7. Tạo GUI Task trên Core 0 (độ ưu tiên 4, Stack 6KB trong Internal SRAM tránh rủi ro PSRAM task stack)
    xTaskCreatePinnedToCore(ui_display_task, "ui_display_task", 6144, NULL, 4, NULL, 0);

    ESP_LOGI(TAG, "UI Display Component successfully initialized and running!");
}

void ui_display_show_voice_overlay(void) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg = {.type = UI_EVT_VOICE_SHOW};
    msg.data.voice_requested_us = (uint32_t)esp_timer_get_time();
    if (xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(50)) != pdTRUE) {
        ESP_LOGW(TAG, "Voice overlay queue full");
    }
}

void ui_display_update_audio_rms(uint16_t rms_level) {
    s_latest_voice_rms = rms_level;
    s_voice_rms_dirty = true;
}

void ui_display_notify_command_pending(const char *cmd_name) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg;
    msg.type = UI_EVT_COMMAND_PENDING;
    if (cmd_name) {
        snprintf(msg.data.cmd.cmd_name, sizeof(msg.data.cmd.cmd_name), "%s", cmd_name);
    } else {
        msg.data.cmd.cmd_name[0] = '\0';
    }
    msg.data.cmd.latency = 0;
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(20));
}

void ui_display_notify_command_executed(const char *cmd_name, uint32_t latency_ms) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg;
    msg.type = UI_EVT_COMMAND_DONE;
    if (cmd_name) {
        snprintf(msg.data.cmd.cmd_name, sizeof(msg.data.cmd.cmd_name), "%s", cmd_name);
    } else {
        msg.data.cmd.cmd_name[0] = '\0';
    }
    msg.data.cmd.latency = latency_ms;
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(20));
}

void ui_display_notify_command_failed(const char *cmd_name) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg;
    msg.type = UI_EVT_COMMAND_FAILED;
    if (cmd_name) {
        snprintf(msg.data.cmd.cmd_name, sizeof(msg.data.cmd.cmd_name), "%s", cmd_name);
    } else {
        msg.data.cmd.cmd_name[0] = '\0';
    }
    msg.data.cmd.latency = 0;
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(20));
}

void ui_display_notify_cloud_speaking(void) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg = {.type = UI_EVT_CLOUD_SPEAKING};
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(20));
}

void ui_display_notify_cloud_interrupted(void) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg = {.type = UI_EVT_CLOUD_INTERRUPTED};
    if (xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(20)) != pdTRUE)
        ui_display_hide_voice_overlay();
}

void ui_display_hide_voice_overlay(void) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg = {.type = UI_EVT_VOICE_HIDE};
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(50));
}

bool ui_display_is_idle(void) {
    return s_is_idle;
}

void ui_display_wake_up(void) {
    on_user_interaction();
}

void ui_display_set_abort_callback(ui_display_abort_cb_t cb) {
    s_abort_cb = cb;
}

void ui_display_trigger_abort(void) {
    if (s_abort_cb) {
        s_abort_cb();
    }
}

void ui_display_set_finish_callback(ui_display_finish_cb_t cb) {
    s_finish_cb = cb;
}

void ui_display_trigger_finish(void) {
    if (s_finish_cb) {
        s_finish_cb();
    }
}

void ui_display_set_wake_callback(ui_display_wake_cb_t cb) {
    s_wake_cb = cb;
}

void ui_display_trigger_wake(void) {
    if (s_wake_cb) {
        s_wake_cb();
    }
}

void ui_display_notify_discovery(commissioner_dev_type_t type, const char *name, const char *id_str, int8_t rssi) {
    if (!s_ui_discovery_queue) return;
    ui_event_msg_t msg;
    msg.data.discovery.type = type;
    if (name) {
        snprintf(msg.data.discovery.name, sizeof(msg.data.discovery.name), "%s", name);
    } else {
        msg.data.discovery.name[0] = '\0';
    }
    if (id_str) {
        snprintf(msg.data.discovery.id_str, sizeof(msg.data.discovery.id_str), "%s", id_str);
    } else {
        msg.data.discovery.id_str[0] = '\0';
    }
    msg.data.discovery.rssi = rssi;
    xQueueOverwrite(s_ui_discovery_queue, &msg);
}

void ui_display_notify_pair_result(bool success, const char *id_str) {
    if (!s_ui_pair_result_queue) return;
    ui_event_msg_t msg;
    msg.data.pair_result.success = success;
    if (id_str) {
        snprintf(msg.data.pair_result.id_str, sizeof(msg.data.pair_result.id_str), "%s", id_str);
    } else {
        msg.data.pair_result.id_str[0] = '\0';
    }
    xQueueOverwrite(s_ui_pair_result_queue, &msg);
}

void ui_display_update_boot_progress(uint8_t percent, const char *status_msg) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg;
    msg.type = UI_EVT_BOOT_PROGRESS;
    msg.data.boot.percent = percent;
    if (status_msg) {
        snprintf(msg.data.boot.status, sizeof(msg.data.boot.status), "%s", status_msg);
    } else {
        msg.data.boot.status[0] = '\0';
    }
    xQueueSend(s_ui_event_queue, &msg, 0);
}

void ui_display_finish_splash(void) {
    if (!s_ui_event_queue) return;
    ui_event_msg_t msg = {.type = UI_EVT_BOOT_FINISH};
    xQueueSend(s_ui_event_queue, &msg, pdMS_TO_TICKS(50));
}
