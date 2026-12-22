#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sys_core.h"
#include "audio_hal.h"
#include "ai_edge.h"
#include "ai_cloud.h"
#include "iot_cloud.h"
#include "mesh_controller.h"
#include "thread_gateway.h"
#include "ui_display.h"
#include "esp_log.h"
#include "esp_system.h"
#include "gateway_state_manager.h"

static const char *TAG = "main";

void app_main(void)
{
    const esp_reset_reason_t reset = esp_reset_reason();
    ESP_LOGI(TAG, "[BOOT_RESET] idf_reason=%d wdt=%d brownout=%d panic=%d", (int)reset,
             reset == ESP_RST_WDT || reset == ESP_RST_TASK_WDT || reset == ESP_RST_INT_WDT,
             reset == ESP_RST_BROWNOUT, reset == ESP_RST_PANIC);
    ESP_LOGI(TAG, "=================================================");
    ESP_LOGI(TAG, ">>> STARTING SMART HOME VOICE GATEWAY (ESP32-S3) <<<");
    ESP_LOGI(TAG, "=================================================");

    // -------------------------------------------------------------
    // GIAI ĐOẠN 1: NỀN TẢNG CORE & STATE MODEL (0% -> 15%)
    // -------------------------------------------------------------
    // 0. Khởi tạo NVS, Netif, Event Loop và mDNS sớm cho toàn bộ hệ thống
    sys_core_platform_init();

    // Khởi tạo Gateway State Manager trung tâm (Nạp NVS registry Relay, Dimmer, Sensor)
    gateway_state_manager_init();

    // Khởi tạo Màn hình ST7789V (SPI DMA + LVGL) và hiển thị Splash Screen ngay lập tức
    ui_display_init();
    ui_display_update_boot_progress(15, "Khởi tạo NVS & State Manager...");
    vTaskDelay(pdMS_TO_TICKS(150));

    // -------------------------------------------------------------
    // GIAI ĐOẠN 2: MẠNG KHÔNG DÂY CỤC BỘ THREAD MESH (15% -> 45%)
    // (Khởi tạo mạng Mesh trước để chuẩn bị hạ tầng điều khiển thiết bị)
    // -------------------------------------------------------------
    ui_display_update_boot_progress(25, "Kết nối Thread RCP (ESP32-H2)...");
    mesh_controller_init();
    if (thread_gateway_is_rcp_connected()) {
        ui_display_update_boot_progress(45, "Thread Mesh sẵn sàng");
    } else {
        ui_display_update_boot_progress(45, "Chế độ độc lập (Không có RCP)");
    }
    vTaskDelay(pdMS_TO_TICKS(150));

    // -------------------------------------------------------------
    // GIAI ĐOẠN 3: PHẦN CỨNG ÂM THANH AUDIO HAL (45% -> 70%)
    // (Cấp phát sớm I2S DMA trong Internal DRAM trước khi bật Wi-Fi)
    // -------------------------------------------------------------
    ui_display_update_boot_progress(50, "Khởi tạo Audio HAL (I2S DMA & VAD)...");
    audio_hal_set_volume(gateway_state_get_speaker_volume());
    audio_hal_init();
    ui_display_update_boot_progress(70, "Audio HAL sẵn sàng");
    vTaskDelay(pdMS_TO_TICKS(150));

    // -------------------------------------------------------------
    // GIAI ĐOẠN 4: KẾT NỐI WI-FI & MẠNG IP (70% -> 90%)
    // (Khởi động Wi-Fi STA hoặc SoftAP QR Provisioning, mDNS, SNTP)
    // -------------------------------------------------------------
    ui_display_update_boot_progress(75, "Đang kết nối mạng Wi-Fi...");
    sys_core_init();
    if (sys_core_is_provisioning()) {
        ui_display_update_boot_progress(90, "Mở chế độ cài đặt Wi-Fi (QR)...");
    } else if (sys_core_is_wifi_connected()) {
        char ip_str[24];
        sys_core_get_ip_str(ip_str, sizeof(ip_str));
        char status_buf[64];
        snprintf(status_buf, sizeof(status_buf), "Wi-Fi kết nối (IP: %s)", ip_str);
        ui_display_update_boot_progress(90, status_buf);
    } else {
        ui_display_update_boot_progress(90, "Chế độ Mạng Cục bộ (Offline)");
    }
    vTaskDelay(pdMS_TO_TICKS(150));

    // -------------------------------------------------------------
    // GIAI ĐOẠN 5: DỊCH VỤ ĐÁM MÂY & TRỢ LÝ GIỌNG NÓI EDGE AI (90% -> 100%)
    // -------------------------------------------------------------
    ui_display_update_boot_progress(95, "Khởi tạo ThingsBoard & Gemini Live...");
    iot_cloud_init();
    ai_cloud_init();
    ui_display_set_abort_callback(ai_edge_abort);
    ui_display_set_finish_callback(ai_edge_finish_speaking);

    ui_display_update_boot_progress(100, "Khởi động hoàn tất! Sẵn sàng.");
    vTaskDelay(pdMS_TO_TICKS(350));

    // -------------------------------------------------------------
    // HOÀN TẤT: CHUYỂN SANG MÀN HÌNH CHỜ & KÍCH HOẠT EDGE AI
    // -------------------------------------------------------------
    ui_display_finish_splash();
    ai_edge_init();

    ESP_LOGI(TAG, "Initialization complete. Gateway running in Standby Mode.");
    sys_core_print_memory_stats("BOOT_COMPLETE");

    // Xóa task main vì các subsystem đều chạy trên các FreeRTOS worker tasks
    vTaskDelete(NULL);
}
