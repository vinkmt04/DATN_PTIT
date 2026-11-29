#include "ui_screen_prov.h"
#include "ui_theme.h"
#include "ui_display.h"
#include "sys_core.h"
#include "esp_timer.h"
#include <string.h>

static lv_obj_t *s_scr_prov = NULL;
static lv_obj_t *s_lbl_prov_status = NULL;
static char s_last_status_text[64] = "";

static void btn_prov_cancel_cb(lv_event_t *e) {
    (void)e;
    static int64_t s_last_cancel_us = 0;
    int64_t now_us = esp_timer_get_time();
    if ((now_us - s_last_cancel_us) < 350000LL) {
        return;
    }
    s_last_cancel_us = now_us;
    ui_display_swallow_touch_until_release();
    ui_screen_prov_update_status("Đang hủy...");
    sys_core_cancel_provisioning();
}

lv_obj_t *ui_screen_prov_init(void) {
    if (s_scr_prov) return s_scr_prov;

    s_scr_prov = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_scr_prov, UI_COLOR_BG, 0);
    lv_obj_clear_flag(s_scr_prov, LV_OBJ_FLAG_SCROLLABLE);

    // Thanh tiêu đề trên cùng (32px)
    lv_obj_t *header = lv_obj_create(s_scr_prov);
    lv_obj_set_size(header, UI_LCD_H_RES, 32);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_color(header, UI_COLOR_CARD_BG, 0);
    lv_obj_set_style_border_color(header, UI_COLOR_CARD_BORDER, 0);
    lv_obj_set_style_border_width(header, 1, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_title = lv_label_create(header);
    lv_obj_center(lbl_title);
    lv_obj_set_style_text_font(lbl_title, &ui_font_vn_14, 0);
    lv_obj_set_style_text_color(lbl_title, UI_COLOR_TEXT_MAIN, 0);
    lv_label_set_text(lbl_title, "Cài đặt Wi-Fi");

    // Bên trái: Khung thẻ trắng 152x152px chứa mã QR (quiet-zone ~11px)
    lv_obj_t *qr_card = lv_obj_create(s_scr_prov);
    lv_obj_set_size(qr_card, 152, 152);
    lv_obj_set_pos(qr_card, 10, 48);
    lv_obj_set_style_bg_color(qr_card, lv_color_white(), 0);
    lv_obj_set_style_border_color(qr_card, UI_COLOR_CARD_BORDER, 0);
    lv_obj_set_style_border_width(qr_card, 1, 0);
    lv_obj_set_style_radius(qr_card, UI_RADIUS_CARD, 0);
    lv_obj_set_style_pad_all(qr_card, 10, 0);
    lv_obj_clear_flag(qr_card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *qr = lv_qrcode_create(qr_card, 128, lv_color_black(), lv_color_white());
    lv_obj_center(qr);
    const char *payload = sys_core_get_prov_qr_payload();
    lv_qrcode_update(qr, payload, strlen(payload));

    // Bên phải: Hướng dẫn, thông tin dự phòng, trạng thái động & nút Hủy
    lv_obj_t *right_panel = lv_obj_create(s_scr_prov);
    lv_obj_set_size(right_panel, 138, 180);
    lv_obj_set_pos(right_panel, 172, 48);
    lv_obj_set_style_bg_opa(right_panel, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(right_panel, 0, 0);
    lv_obj_set_style_pad_all(right_panel, 0, 0);
    lv_obj_clear_flag(right_panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl_guide = lv_label_create(right_panel);
    lv_obj_set_width(lbl_guide, 138);
    lv_obj_set_pos(lbl_guide, 0, 0);
    lv_label_set_long_mode(lbl_guide, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lbl_guide, &ui_font_vn_14, 0);
    lv_obj_set_style_text_color(lbl_guide, UI_COLOR_TEXT_MAIN, 0);
    lv_label_set_text(lbl_guide, "Mở app ESP SoftAP\nđể quét mã QR");

    lv_obj_t *lbl_info = lv_label_create(right_panel);
    lv_obj_set_width(lbl_info, 138);
    lv_obj_set_pos(lbl_info, 0, 44);
    lv_label_set_long_mode(lbl_info, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(lbl_info, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_info, UI_COLOR_TEXT_MUTED, 0);
    lv_label_set_text(lbl_info, "SSID: PROV_Voice_Gateway\nPoP: 12345678");

    s_lbl_prov_status = lv_label_create(right_panel);
    lv_obj_set_width(s_lbl_prov_status, 138);
    lv_obj_set_pos(s_lbl_prov_status, 0, 92);
    lv_label_set_long_mode(s_lbl_prov_status, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(s_lbl_prov_status, &ui_font_vn_14, 0);
    lv_obj_set_style_text_color(s_lbl_prov_status, UI_COLOR_ACCENT_BLUE, 0);
    lv_label_set_text(s_lbl_prov_status, sys_core_get_prov_status_text());

    lv_obj_t *btn_cancel = lv_btn_create(right_panel);
    lv_obj_set_size(btn_cancel, 106, 36);
    lv_obj_align(btn_cancel, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(btn_cancel, lv_color_hex(0xE5E5EA), 0);
    lv_obj_set_style_radius(btn_cancel, UI_RADIUS_BUTTON, 0);
    lv_obj_set_ext_click_area(btn_cancel, 8);
    lv_obj_add_event_cb(btn_cancel, btn_prov_cancel_cb, LV_EVENT_PRESSED, NULL);

    lv_obj_t *lbl_cancel = lv_label_create(btn_cancel);
    lv_obj_center(lbl_cancel);
    lv_obj_set_style_text_font(lbl_cancel, &ui_font_vn_14, 0);
    lv_obj_set_style_text_color(lbl_cancel, UI_COLOR_TEXT_MAIN, 0);
    lv_label_set_text(lbl_cancel, "Hủy");

    return s_scr_prov;
}

void ui_screen_prov_update_status(const char *status_text) {
    if (!s_lbl_prov_status || !status_text) return;
    if (strcmp(s_last_status_text, status_text) != 0) {
        strncpy(s_last_status_text, status_text, sizeof(s_last_status_text) - 1);
        s_last_status_text[sizeof(s_last_status_text) - 1] = '\0';
        lv_label_set_text(s_lbl_prov_status, s_last_status_text);
    }
}
