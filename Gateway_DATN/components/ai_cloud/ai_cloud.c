#include "ai_cloud.h"
#include "live_reply.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "mbedtls/base64.h"
#include "esp_heap_caps.h"
#include "esp_crt_bundle.h"
#include "audio_hal.h"
#include "mesh_controller.h"
#include "gateway_state_manager.h"
#include "esp_timer.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "freertos/semphr.h"
#include "freertos/ringbuf.h"

extern void ai_edge_stop_recording(void);

static const char *TAG = "ai_cloud";

#if __has_include("app_secrets.h")
#include "app_secrets.h"
#endif

// Live API (WebSockets) Configuration
#ifndef GEMINI_API_KEY
#define GEMINI_API_KEY "YOUR_GEMINI_API_KEY"
#endif
#define GEMINI_WS_URL "wss://generativelanguage.googleapis.com/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent?key=" GEMINI_API_KEY

// Kích thước tĩnh cho bộ đệm PCM gom gói 180ms, Base64 và JSON (cấp phát 1 lần trong PSRAM)
#define TX_PCM_BATCH_BYTES 5760    // 180ms @ 16kHz 16-bit -> Base64 = 7680 bytes (< 8192)
#define TX_BASE64_BUF_SIZE 8192
#define TX_JSON_BUF_SIZE   10240
#define WS_RX_BUF_SIZE     262144  // 256KB: Nuốt trọn mọi frame từ Google (40KB - 80KB) không bao giờ tràn
#define RX_PCM_BUF_SIZE    196608  // 192KB: Chứa tối đa ~4 giây âm thanh PCM 24kHz 16-bit giải mã từ Base64
static uint8_t *s_tx_pcm_buf = NULL;
static size_t s_tx_pcm_len = 0;
static int64_t s_tx_pcm_first_ms = 0;
static unsigned char *s_tx_base64_buf = NULL;
static char *s_tx_json_buf = NULL;
static char *s_ws_rx_buf = NULL;
static size_t s_ws_rx_len = 0;
static unsigned char *s_rx_pcm_buf = NULL;

// Timeouts
// Give short buffered input a separate no-activity deadline. Normal first
// response and tool deadlines remain in force once the server detects speech.
#define LIVE_ACTIVITY_GRACE_MS 3500
#define LIVE_SHORT_PCM_LIMIT (2U * 16000U * sizeof(int16_t))
#define RESPONSE_TIMEOUT_MS  8000   // Chờ phản hồi/toolCall đầu tiên từ Gemini sau khi chốt câu: 8s
#define CHUNK_TIMEOUT_MS     5000   // Chờ chunk tiếp theo giữa chừng: 5s (phản ứng nhanh khi cloud ngừng cấp audio)
#define WS_KEEP_ALIVE_TIMEOUT_MS 15000 // Giữ kết nối ngầm 15 giây (Keep-Alive Idle Pool)
#define WS_RECONNECT_COOLDOWN_MS 300   // Cooldown kết nối lại 300ms (đủ cho lwIP TCP socket teardown, không chặn câu lệnh liên tiếp)

typedef enum {
    AI_STATE_IDLE = 0,
    AI_STATE_BUFFERING,
    AI_STATE_RECORDING,
    AI_STATE_WAITING_AI,
    AI_STATE_EXECUTING_TOOL,
    AI_STATE_WAITING_POST_TOOL_SPEECH,
    AI_STATE_SPEAKING,
} ai_gateway_state_t;

// Các cờ sự kiện điều khiển bất đồng bộ (Task Notification Bitmask) gửi tới cloud_tx_task
#define CLOUD_EVT_ABORT            (1 << 0) // Lỗi mạng hoặc ngắt khẩn cấp
#define CLOUD_EVT_CANCEL           (1 << 1) // Hủy do khớp lệnh cục bộ Model 2 hoặc No-speech
#define CLOUD_EVT_TIMEOUT          (1 << 2) // Hết hạn Response Timeout từ software timer
#define CLOUD_EVT_KEEP_ALIVE_EXP   (1 << 3) // Hết hạn 15s Keep-Alive pool
#define CLOUD_EVT_START_TURN       (1 << 4) // Bắt đầu lượt thu âm mới (BUFFERING)
#define CLOUD_EVT_END_TURN         (1 << 5) // Dứt câu nói, xả hết audio để gửi activityEnd
#define CLOUD_EVT_WS_CLEANUP       (1 << 6) // Đóng sạch WebSocket bị lỗi/lệch khung mà không cắt ngang Jitter Buffer loa
#define CLOUD_EVT_WS_CONNECTED     (1 << 7) // WebSocket kết nối -> gửi Setup Frame từ cloud_tx_task
#define CLOUD_EVT_SEND_TOOL_RESP   (1 << 8) // Tool response sẵn sàng -> gửi từ cloud_tx_task
#define CLOUD_EVT_COMMIT_TURN      (1 << 9) // Chuyển từ BUFFERING sang RECORDING (bắt đầu stream cloud)

static volatile ai_gateway_state_t s_current_state = AI_STATE_IDLE;
static TimerHandle_t s_session_timer = NULL;
static TimerHandle_t s_keep_alive_timer = NULL;
static SemaphoreHandle_t ws_mutex = NULL;
static SemaphoreHandle_t s_tx_rb_mutex = NULL;
static SemaphoreHandle_t s_tool_resp_mutex = NULL;
static char s_pending_tool_resp[1536] = {0};

static esp_websocket_client_handle_t ws_client = NULL;
static volatile bool s_ws_task_active = false;
static volatile bool s_is_ws_connected = false;
static volatile bool s_is_ws_connecting = false;
static volatile bool s_is_ws_stopping = false;
static volatile bool s_setup_complete = false;
static uint32_t s_last_disconnect_time_ms = 0;

// Cờ theo dõi trạng thái đã truyền audio trong lượt (phục vụ keep-alive / clean session khi hủy)
static volatile uint32_t s_turn_generation;
static volatile uint32_t s_timeout_generation;
static volatile uint32_t s_pcm_bytes_sent;
static volatile bool s_stt_seen;
static volatile bool s_server_activity_started;
static volatile bool s_audio_sent_in_turn = false;
static volatile bool s_turn_ending = false;
static volatile bool s_server_activity_ended = false;
#define TOOL_BIT_DIMMER (1 << 0)
#define TOOL_BIT_RELAY  (1 << 1)

static volatile int s_tool_call_count = 0;
static volatile uint8_t s_tools_ok_mask = 0;
static volatile uint8_t s_tools_err_mask = 0;
static volatile bool s_tool_resp_tx_done = false;
static char s_last_stt_text[256] = {0};
static volatile bool s_mute_response_audio = false;
static volatile bool s_ws_rx_reset_req = false;
static int64_t s_tool_resp_sent_ms = 0;
static volatile bool s_pending_direct_text_turn = false;
static char s_direct_text_prompt[384] = {0};

// RingBuffer TX: Chứa âm thanh mic từ ai_edge truyền sang (256KB trong PSRAM ~ 8 giây âm thanh)
// Giúp luồng thu âm mic KHÔNG BAO GIỜ BỊ BLOCK bởi mạng!
static RingbufHandle_t s_tx_audio_ringbuf = NULL;
static TaskHandle_t s_tx_task_handle = NULL;

// RingBuffer RX JSON (RINGBUF_TYPE_NOSPLIT trong PSRAM) & Consumer Task trên Core 1:
// Tách biệt hoàn toàn luồng đọc WebSocket TLS (Core 0) khỏi luồng parse JSON / decode Base64 PCM (Core 1).
static RingbufHandle_t s_rx_json_ringbuf = NULL;
static TaskHandle_t s_rx_task_handle = NULL;
// Tag each message at its first fragment. Invalidating an old turn must
// not drain messages arriving for the next turn while the consumer is asleep.
static bool s_ws_failure_handled;
static bool s_interrupted;
static uint32_t s_rx_epoch;
static uint32_t s_rx_connection;
static rx_stamp_t s_frame_stamp;

static void invalidate_rx(void) {
    __atomic_add_fetch(&s_rx_epoch, 1, __ATOMIC_RELEASE);
}

static uint32_t rx_epoch(void) {
    return __atomic_load_n(&s_rx_epoch, __ATOMIC_ACQUIRE);
}

static volatile bool expecting_first_chunk = false;
static volatile bool s_gen_complete_received = false;
static volatile bool s_abort_handling = false;
static volatile bool s_abort_pending = false;
static int64_t s_last_error_sound_ms = 0;
static volatile uint8_t s_setup_reg_mask = 0xFF;
static volatile bool s_ws_reprewarm_needed = false;

static void reset_turn_flags(bool reset_mute) {
    s_turn_ending = false;
    s_audio_sent_in_turn = false;
    s_server_activity_ended = false;
    s_tx_pcm_len = 0;
    s_tx_pcm_first_ms = 0;
    s_tool_call_count = 0;
    s_tools_ok_mask = 0;
    s_tools_err_mask = 0;
    s_tool_resp_tx_done = false;
    s_gen_complete_received = false;
    s_abort_pending = false;
    s_pending_direct_text_turn = false;
    s_direct_text_prompt[0] = '\0';
    s_last_stt_text[0] = '\0';
    if (reset_mute) {
        s_mute_response_audio = false;
    }
}

void ai_cloud_abort(void) {
    if (!s_tx_task_handle || s_abort_pending || s_abort_handling || s_current_state == AI_STATE_IDLE) {
        return;
    }
    s_abort_pending = true;
    invalidate_rx();
    ESP_LOGW(TAG, "ai_cloud_abort() requested -> Notifying worker task...");
    xTaskNotify(s_tx_task_handle, CLOUD_EVT_ABORT, eSetBits);
}

bool ai_cloud_take_interruption(void) {
    return __atomic_exchange_n(&s_interrupted, false, __ATOMIC_ACQ_REL);
}

// The RX consumer drains all preceding PCM and completion messages before
// publishing IDLE. Never replay a partial response or a possible tool call.
static void finish_disconnected_reply(rx_stamp_t event) {
    live_reply_end_t end = live_reply_end(event, rx_epoch(),
        __atomic_load_n(&s_rx_connection, __ATOMIC_ACQUIRE),
        s_current_state == AI_STATE_SPEAKING, s_gen_complete_received, s_mute_response_audio);
    if (end == LIVE_IGNORE) return;
    invalidate_rx();
    if (s_session_timer) xTimerStop(s_session_timer, 0);
    if (!s_mute_response_audio) audio_hal_force_start_playing();
    audio_hal_set_turn_active(false);
    reset_turn_flags(true);
    __atomic_store_n(&s_interrupted, end == LIVE_INTERRUPTED, __ATOMIC_RELEASE);
    s_current_state = AI_STATE_IDLE;
}

static void recover_from_ws_failure(const char *reason, bool force_close_socket) {
    // CLOSE, CLOSED, DISCONNECTED and FINISH can describe the same failure.
    if (s_is_ws_stopping || __atomic_exchange_n(&s_ws_failure_handled, true, __ATOMIC_ACQ_REL)) return;
    s_is_ws_connected = false;
    s_is_ws_connecting = false;
    s_setup_complete = false;
    s_last_disconnect_time_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    s_ws_rx_reset_req = true;
    if (s_keep_alive_timer) xTimerStop(s_keep_alive_timer, 0);
    if (s_current_state == AI_STATE_SPEAKING) {
        const rx_stamp_t end = { .epoch = rx_epoch(),
            .connection = __atomic_load_n(&s_rx_connection, __ATOMIC_ACQUIRE) };
        ESP_LOGW(TAG, "[WS RECOVERY] %s during reply, draining received audio", reason);
        // A stamp alone represents EOF. JSON items always include at least a NUL.
        // Do not block the WebSocket task if the RX queue is saturated.
        if (!s_rx_json_ringbuf || xRingbufferSend(s_rx_json_ringbuf, &end, sizeof(end), 0) != pdTRUE) {
            ESP_LOGW(TAG, "[WS RECOVERY] RX queue full, draining decoded PCM only");
            finish_disconnected_reply(end);
        }
        if (force_close_socket && s_tx_task_handle)
            xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CLEANUP, eSetBits);
        return;
    }
    invalidate_rx();
    if (s_current_state == AI_STATE_BUFFERING) {
        ESP_LOGW(TAG, ">>> [WS RECOVERY] Kết nối Keep-Alive cũ vừa đóng (%s) khi đang BUFFERING -> Giữ nguyên lượt thu âm hiện tại! <<<", reason);
        if (force_close_socket && s_tx_task_handle) {
            xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CLEANUP, eSetBits);
        }
    } else if (s_current_state != AI_STATE_IDLE) {
        if (!s_abort_pending && !s_abort_handling) {
            ESP_LOGE(TAG, ">>> [WS RECOVERY] %s giữa lượt (state=%d) -> Abort lượt nói! <<<", reason, (int)s_current_state);
            if (s_tx_task_handle) {
                ai_cloud_abort(); // Để CLOUD_EVT_ABORT tự gọi reset_turn_flags(true) & xử lý âm báo lỗi an toàn trên Core 1
            } else {
                reset_turn_flags(true);
                s_current_state = AI_STATE_IDLE;
            }
        }
    } else if (force_close_socket && s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CLEANUP, eSetBits);
    }
}

static void session_timer_cb(TimerHandle_t xTimer) {
    s_timeout_generation = s_turn_generation;
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_TIMEOUT, eSetBits);
    }
}

static const char *find_json_key_val(const char *obj_start, const char *obj_end, const char *quoted_key) {
    if (!obj_start || !obj_end || !quoted_key || obj_start >= obj_end) return NULL;
    size_t key_len = strlen(quoted_key);
    const char *cur = obj_start;
    while (cur < obj_end) {
        const char *found = strstr(cur, quoted_key);
        if (!found || found + key_len > obj_end) return NULL;
        const char *p = found + key_len;
        while (p < obj_end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
            p++;
        }
        if (p < obj_end && *p == ':') {
            p++;
            while (p < obj_end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
                p++;
            }
            return (p < obj_end) ? p : NULL;
        }
        cur = found + key_len;
    }
    return NULL;
}

static bool stt_mentions_missing_device(const char *stt, const gateway_device_state_t *st) {
    if (!stt || !st || stt[0] == '\0') return false;
    char lower[256];
    size_t i = 0;
    for (; stt[i] != '\0' && i < sizeof(lower) - 1; i++) {
        char c = stt[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
        lower[i] = c;
    }
    lower[i] = '\0';

    if (strstr(lower, "quạt") || strstr(lower, "Quạt") ||
        strstr(lower, "tivi") || strstr(lower, "ti vi") ||
        strstr(lower, "điều hòa") || strstr(lower, "Điều hòa") ||
        strstr(lower, "điều hoà") || strstr(lower, "Điều hoà") ||
        strstr(lower, "máy lạnh") || strstr(lower, "nóng lạnh") ||
        strstr(lower, "máy bơm")) {
        return true;
    }
    if (!st->dimmer_registered && (strstr(lower, "đèn") || strstr(lower, "Đèn"))) {
        return true;
    }
    if (!st->relay_registered && (strstr(lower, "công tắc") || strstr(lower, "Công tắc"))) {
        return true;
    }
    return false;
}

static void parse_server_message(const char *json_string, rx_stamp_t stamp) {
    // Statistics are owned by the single RX consumer.
    static uint32_t last_audio_ms, audio_bytes, audio_packets, max_gap_ms, max_queue_ms;
    static uint32_t decode_max_us, dropped_bytes;
    if (!json_string || json_string[0] == '\0') {
        return;
    }

    // Chốt chặn JSON (Frame Desync Guard): Mọi thông điệp hợp lệ từ Gemini Live API đều là JSON Object bắt đầu bằng '{'
    const char *trim = json_string;
    while (*trim == ' ' || *trim == '\t' || *trim == '\r' || *trim == '\n') {
        trim++;
    }
    if (*trim != '{') {
        ESP_LOGE(TAG, ">>> [FRAME DESYNC GUARD] Phát hiện thông điệp không phải JSON hợp lệ ('%.24s') -> Phục hồi & đóng phiên! <<<", trim);
        recover_from_ws_failure("Invalid non-JSON message", true);
        return;
    }

    // 1. Kiểm tra xác nhận hoàn tất thiết lập từ Gemini Live API
    if (strstr(json_string, "\"setupComplete\"")) {
        if (!s_is_ws_connected || s_is_ws_stopping) return;
        ESP_LOGI(TAG, ">>> [GEMINI LIVE] Setup Complete! Connection Ready for Realtime Audio. <<<");
        s_setup_complete = true;
        if (s_current_state == AI_STATE_IDLE && !s_turn_ending && s_keep_alive_timer) {
            xTimerStop(s_keep_alive_timer, 0);
            xTimerStart(s_keep_alive_timer, 0);
            ESP_LOGI(TAG, ">>> [KEEP-ALIVE POOL] Setup hoàn tất khi đang IDLE -> Bật timer 15s chống treo 120s! <<<");
        }
        return;
    }

    // 2. Bắt lỗi từ máy chủ Google API (Chỉ kích hoạt nếu không phải trường error nằm trong serverContent hoặc toolCall)
    if (!strstr(json_string, "\"serverContent\"") && !strstr(json_string, "\"toolCall\"") && strstr(json_string, "\"error\"")) {
        ESP_LOGE(TAG, "Gemini API Server Error: %s", json_string);
        ai_cloud_abort();
        return;
    }

    // Chốt chặn 1 (State Guard): Nếu Gateway đang ở AI_STATE_IDLE, đang AI_STATE_BUFFERING (chưa gửi dữ liệu lượt mới),
    // hoặc đang abort/flush -> hủy bỏ ngay lập tức mọi gói tin trễ từ lượt cũ trên kênh Keep-Alive!
    if (s_current_state == AI_STATE_IDLE ||
        s_current_state == AI_STATE_BUFFERING ||
        s_abort_handling || s_abort_pending || stamp.epoch != rx_epoch()) {
        return;
    }
    // Bảo vệ thêm ở AI_STATE_RECORDING: nếu chưa gửi bất kỳ âm thanh hay direct text nào của lượt hiện tại
    // thì không thể có phản hồi hợp lệ từ server cho lượt này (chặn gói turnComplete/generationComplete rơi trễ).
    if (s_current_state == AI_STATE_RECORDING && !s_audio_sent_in_turn && !s_pending_direct_text_turn) {
        return;
    }

    // 3. Xử lý nhận diện giọng nói Người Dùng (STT) nếu có
    const char *stt_tag = strstr(json_string, "\"inputTranscription\"");
    if (stt_tag) {
        const char *text_key = strstr(stt_tag, "\"text\"");
        if (text_key) {
            const char *val_start = strchr(text_key + 6, '\"');
            if (val_start) {
                val_start++;
                const char *val_end = strchr(val_start, '\"');
                while (val_end && *(val_end - 1) == '\\') {
                    val_end = strchr(val_end + 1, '\"');
                }
                if (val_end && val_end > val_start) {
                    s_stt_seen = true;
                    char stt_buf[256];
                    size_t len = val_end - val_start;
                    if (len >= sizeof(stt_buf)) len = sizeof(stt_buf) - 1;
                    memcpy(stt_buf, val_start, len);
                    stt_buf[len] = '\0';
                    size_t cur_len = strlen(s_last_stt_text);
                    if (cur_len > 0 && cur_len + 1 < sizeof(s_last_stt_text)) {
                        s_last_stt_text[cur_len++] = ' ';
                        s_last_stt_text[cur_len] = '\0';
                    }
                    size_t avail = (cur_len + 1 < sizeof(s_last_stt_text)) ? (sizeof(s_last_stt_text) - 1 - cur_len) : 0;
                    if (avail > 0) {
                        size_t copy_len = (len < avail) ? len : avail;
                        memcpy(s_last_stt_text + cur_len, stt_buf, copy_len);
                        s_last_stt_text[cur_len + copy_len] = '\0';
                    }
                    ESP_LOGW(TAG, "User Said (STT): \"%s\"", stt_buf);
                }
            }
        }
    }

    // 4. Trích xuất nội dung văn bản trả lời của Gemini (text)
    const char *text_source = strstr(json_string, "\"outputTranscription\"");
    if (!text_source) {
        text_source = strstr(json_string, "\"modelTurn\"");
    }
    if (text_source) {
        const char *text_key = strstr(text_source, "\"text\"");
        if (text_key) {
            const char *colon = strchr(text_key + 6, ':');
            if (colon) {
                const char *val_start = strchr(colon, '\"');
                if (val_start) {
                    val_start++;
                    const char *val_end = strchr(val_start, '\"');
                    while (val_end && *(val_end - 1) == '\\') {
                        val_end = strchr(val_end + 1, '\"');
                    }
                    if (val_end && val_end > val_start) {
                        char reply_buf[256];
                        size_t len = val_end - val_start;
                        if (len >= sizeof(reply_buf)) len = sizeof(reply_buf) - 1;
                        memcpy(reply_buf, val_start, len);
                        reply_buf[len] = '\0';

                        // Lọc sạch các thẻ rác XML/HTML/SSML như \u003caudio src=\"say:...\"/\u003e
                        char *say_pos = strstr(reply_buf, "say:");
                        if (say_pos) {
                            say_pos += 4;
                            char *quote_end = strchr(say_pos, '\"');
                            if (quote_end) *quote_end = '\0';
                            ESP_LOGI(TAG, "Gemini Reply: %s", say_pos);
                        } else if (strstr(reply_buf, "\\u003c") || strstr(reply_buf, "<audio")) {
                            // Bỏ qua log thẻ rác XML
                        } else {
                            ESP_LOGI(TAG, "Gemini Reply: %s", reply_buf);
                        }
                    }
                }
            }
        }
    }

    // 4.1 Xử lý Function Calling chính thức từ Gemini Live (Gemini Tools)
    const char *tool_call = strstr(json_string, "\"toolCall\"");
    if (tool_call) {
        // Chốt chặn vòng lặp vô hạn: >= 3 lần thì ngắt cứng WS
        if (s_tool_call_count >= 3) {
            ESP_LOGW(TAG, ">>> [STATE GUARD] Phát hiện tin nhắn toolCall lặp lại lần %d! Ngắt kết nối WebSocket ngay lập tức để cắt đứt vòng lặp... <<<",
                     s_tool_call_count + 1);
            if (s_tools_ok_mask != 0 && s_tools_err_mask == 0) {
                s_mute_response_audio = true;
            }
            ai_cloud_abort();
            return;
        }

        ESP_LOGI(TAG, ">>> [GEMINI TOOL CALL RECEIVED (#%d)] <<<", s_tool_call_count + 1);

        s_turn_ending = false;
        s_current_state = AI_STATE_EXECUTING_TOOL;
        s_tool_call_count++;
        s_tool_resp_tx_done = false;
        s_gen_complete_received = false;
        bool has_tool_error = false;
        bool has_query_tool = false;
        bool all_already_ok = true;

        char func_responses_json[1280] = {0};
        size_t resp_offset = 0;
        int call_count = 0;

        const char *fc_start = strstr(tool_call, "\"functionCalls\"");
        const char *arr_start = fc_start ? strchr(fc_start, '[') : NULL;
        const char *obj_search = arr_start ? arr_start : tool_call;

        while ((obj_search = strchr(obj_search, '{')) != NULL) {
            // Xác định phạm vi {...} của functionCall này bằng cách đếm ngoặc
            int depth = 0;
            const char *p = obj_search;
            const char *obj_end = NULL;
            while (*p) {
                if (*p == '{') depth++;
                else if (*p == '}') {
                    depth--;
                    if (depth == 0) {
                        obj_end = p;
                        break;
                    }
                }
                p++;
            }
            if (!obj_end) break;

            // Kiểm tra xem trong {...} này có chứa "name" : ... không
            const char *name_val = find_json_key_val(obj_search, obj_end, "\"name\"");
            if (!name_val) {
                obj_search = obj_end + 1;
                continue;
            }

            // 1. Trích xuất fn_name
            char fn_name[64] = {0};
            if (*name_val == '\"') {
                const char *n_start = name_val + 1;
                const char *n_end = strchr(n_start, '\"');
                if (n_end && n_end <= obj_end) {
                    size_t n_len = n_end - n_start;
                    if (n_len >= sizeof(fn_name)) n_len = sizeof(fn_name) - 1;
                    memcpy(fn_name, n_start, n_len);
                    fn_name[n_len] = '\0';
                }
            }

            // 2. Trích xuất call_id
            char call_id[64] = {0};
            const char *id_val = find_json_key_val(obj_search, obj_end, "\"id\"");
            if (id_val && *id_val == '\"') {
                const char *id_start = id_val + 1;
                const char *id_end = strchr(id_start, '\"');
                if (id_end && id_end <= obj_end) {
                    size_t id_len = id_end - id_start;
                    if (id_len >= sizeof(call_id)) id_len = sizeof(call_id) - 1;
                    memcpy(call_id, id_start, id_len);
                    call_id[id_len] = '\0';
                }
            }

            bool is_query = (strcmp(fn_name, "get_device_status") == 0);
            uint8_t dev_bit = 0;
            if (!is_query) {
                if (strcmp(fn_name, "control_dimmer") == 0) {
                    dev_bit = TOOL_BIT_DIMMER;
                } else if (strcmp(fn_name, "control_relay") == 0) {
                    dev_bit = TOOL_BIT_RELAY;
                }
            }

            bool already_ok = (!is_query && dev_bit != 0) && ((s_tools_ok_mask & dev_bit) != 0);
            bool already_err = (!is_query && dev_bit != 0) && ((s_tools_err_mask & dev_bit) != 0);

            char result_msg[256] = "Đã thực hiện";
            bool item_error = false;

            if (is_query) {
                all_already_ok = false;
                has_query_tool = true;
                item_error = false;

                char target[24] = "all";
                const char *tgt_val = find_json_key_val(obj_search, obj_end, "\"target\"");
                if (tgt_val && *tgt_val == '\"') {
                    const char *t_start = tgt_val + 1;
                    const char *t_end = strchr(t_start, '\"');
                    if (t_end && t_end <= obj_end) {
                        size_t t_len = t_end - t_start;
                        if (t_len >= sizeof(target)) t_len = sizeof(target) - 1;
                        for (size_t i = 0; i < t_len; i++) {
                            char c = t_start[i];
                            if (c >= 'A' && c <= 'Z') c = (char)(c + ('a' - 'A'));
                            target[i] = c;
                        }
                        target[t_len] = '\0';
                    }
                }

                bool want_all = (target[0] == '\0' || strcmp(target, "all") == 0);
                bool want_sensor = want_all || (strstr(target, "sensor") != NULL);
                bool want_dimmer = want_all || (strstr(target, "dimmer") != NULL || strstr(target, "light") != NULL);
                bool want_relay  = want_all || (strstr(target, "relay") != NULL || strstr(target, "switch") != NULL);

                gateway_device_state_t cur_st;
                gateway_state_get(&cur_st);

                size_t r_off = 0;
                result_msg[0] = '\0';
                if (want_sensor && cur_st.sensor_registered) {
                    int n = 0;
                    if (cur_st.sensor_node_online && cur_st.sensor_valid) {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Cảm biến DHT11 trực tuyến: Nhiệt độ %.1f độ C, Độ ẩm %.1f%%. ",
                                     cur_st.temperature, cur_st.humidity);
                    } else {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Cảm biến DHT11 đang ngoại tuyến (chưa có số liệu). ");
                    }
                    if (n > 0 && r_off + (size_t)n < sizeof(result_msg)) r_off += (size_t)n;
                }
                if (want_dimmer && cur_st.dimmer_registered) {
                    int n = 0;
                    if (cur_st.dimmer_node_online) {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Đèn trực tuyến: đang %s (độ sáng %u%%). ",
                                     cur_st.dimmer_on ? "BẬT" : "TẮT", cur_st.dimmer_brightness);
                    } else {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Đèn đang ngoại tuyến. ");
                    }
                    if (n > 0 && r_off + (size_t)n < sizeof(result_msg)) r_off += (size_t)n;
                }
                if (want_relay && cur_st.relay_registered) {
                    int n = 0;
                    if (cur_st.relay_node_online) {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Công tắc trực tuyến: đang %s. ",
                                     cur_st.relay_on ? "BẬT" : "TẮT");
                    } else {
                        n = snprintf(result_msg + r_off, sizeof(result_msg) - r_off,
                                     "Công tắc đang ngoại tuyến. ");
                    }
                    if (n > 0 && r_off + (size_t)n < sizeof(result_msg)) r_off += (size_t)n;
                }
                if (r_off == 0) {
                    snprintf(result_msg, sizeof(result_msg),
                             !want_all
                                 ? "Thiết bị này chưa được ghép nối trong hệ thống."
                                 : "Hiện chưa có thiết bị nào được ghép nối trong hệ thống.");
                }
                ESP_LOGI(TAG, ">>> [TOOL QUERY] get_device_status(target='%s') -> %s <<<", target, result_msg);
            } else if (already_ok) {
                item_error = false;
                ESP_LOGI(TAG, ">>> [TOOL DEDUP] '%s' đã thành công trong lượt -> Trả OK không chạy lại phần cứng <<<", fn_name);
            } else if (already_err) {
                all_already_ok = false;
                item_error = true;
                ESP_LOGW(TAG, ">>> [RETRY REJECTED #%d] Fn: '%s' | ID: '%s' (đã lỗi trong lượt) <<<", call_count + 1, fn_name, call_id);
            } else {
                all_already_ok = false;
                // 3. Trích xuất action
                char action[32] = {0};
                const char *act_val = find_json_key_val(obj_search, obj_end, "\"action\"");
                if (act_val && *act_val == '\"') {
                    const char *a_start = act_val + 1;
                    const char *a_end = strchr(a_start, '\"');
                    if (a_end && a_end <= obj_end) {
                        size_t a_len = a_end - a_start;
                        if (a_len >= sizeof(action)) a_len = sizeof(action) - 1;
                        memcpy(action, a_start, a_len);
                        action[a_len] = '\0';
                    }
                }

                // 4. Trích xuất brightness
                int brightness = -1;
                const char *b_val = find_json_key_val(obj_search, obj_end, "\"brightness\"");
                if (b_val) {
                    const char *bp = b_val;
                    if (*bp == '\"') bp++;
                    if (bp < obj_end && *bp >= '0' && *bp <= '9') {
                        sscanf(bp, "%d", &brightness);
                    }
                }

                ESP_LOGW(TAG, ">>> [TOOL PARSED #%d] Fn: '%s' | Action: '%s' | Bright: %d | ID: '%s' <<<",
                         call_count + 1, fn_name, action, brightness, call_id);

                gateway_device_state_t cur_st;
                gateway_state_get(&cur_st);

                if (strcmp(fn_name, "control_dimmer") == 0) {
                    if (!cur_st.dimmer_registered) {
                        ESP_LOGW(TAG, ">>> [TOOL GUARD]: control_dimmer - Đèn chưa đăng ký vào mạng Thread <<<");
                        snprintf(result_msg, sizeof(result_msg), "Lỗi: Đèn chưa được kết nối vào hệ thống");
                        item_error = true;
                    } else if (!cur_st.dimmer_node_online) {
                        ESP_LOGW(TAG, ">>> [TOOL GUARD]: control_dimmer - Đèn hiện đang ngoại tuyến <<<");
                        snprintf(result_msg, sizeof(result_msg), "Lỗi: Đèn hiện đang ngoại tuyến, vui lòng kiểm tra nguồn");
                        item_error = true;
                    } else {
                        if (strcmp(action, "turn_off") == 0 || strcmp(action, "off") == 0) {
                            ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: CMD:DIMMER:OFF <<<");
                            mesh_controller_send_command("CMD:DIMMER:OFF");
                            snprintf(result_msg, sizeof(result_msg), "Đã tắt đèn");
                        } else if (strcmp(action, "set_brightness") == 0 ||
                                   ((strcmp(action, "turn_on") == 0 || strcmp(action, "on") == 0) && brightness > 0)) {
                            if (brightness < 0) brightness = 80;
                            if (brightness > 100) brightness = 100;
                            if (brightness == 0) {
                                ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: CMD:DIMMER:OFF (brightness=0) <<<");
                                mesh_controller_send_command("CMD:DIMMER:OFF");
                                snprintf(result_msg, sizeof(result_msg), "Đã tắt đèn");
                            } else {
                                char cmd_buf[32];
                                snprintf(cmd_buf, sizeof(cmd_buf), "CMD:DIMMER:SET:%d", brightness);
                                ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: %s <<<", cmd_buf);
                                mesh_controller_send_command(cmd_buf);
                                snprintf(result_msg, sizeof(result_msg), "Đã chỉnh độ sáng đèn lên %d%%", brightness);
                            }
                        } else if (strcmp(action, "turn_on") == 0 || strcmp(action, "on") == 0) {
                            ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: CMD:DIMMER:ON <<<");
                            mesh_controller_send_command("CMD:DIMMER:ON");
                            snprintf(result_msg, sizeof(result_msg), "Đã bật đèn");
                        }
                    }
                } else if (strcmp(fn_name, "control_relay") == 0) {
                    if (!cur_st.relay_registered) {
                        ESP_LOGW(TAG, ">>> [TOOL GUARD]: control_relay - Relay chưa đăng ký vào mạng Thread <<<");
                        snprintf(result_msg, sizeof(result_msg), "Lỗi: Công tắc chưa được kết nối vào hệ thống");
                        item_error = true;
                    } else if (!cur_st.relay_node_online) {
                        ESP_LOGW(TAG, ">>> [TOOL GUARD]: control_relay - Relay hiện đang ngoại tuyến <<<");
                        snprintf(result_msg, sizeof(result_msg), "Lỗi: Công tắc hiện đang ngoại tuyến, vui lòng kiểm tra nguồn");
                        item_error = true;
                    } else {
                        if (strcmp(action, "turn_on") == 0 || strcmp(action, "on") == 0) {
                            ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: CMD:RELAY:ON <<<");
                            mesh_controller_send_command("CMD:RELAY:ON");
                            snprintf(result_msg, sizeof(result_msg), "Đã bật công tắc");
                        } else if (strcmp(action, "turn_off") == 0 || strcmp(action, "off") == 0) {
                            ESP_LOGW(TAG, ">>> [TOOL EXEC -> THREAD MESH]: CMD:RELAY:OFF <<<");
                            mesh_controller_send_command("CMD:RELAY:OFF");
                            snprintf(result_msg, sizeof(result_msg), "Đã tắt công tắc");
                        }
                    }
                }

                if (dev_bit != 0) {
                    if (item_error) s_tools_err_mask |= dev_bit;
                    else s_tools_ok_mask |= dev_bit;
                }
            }

            if (item_error) {
                has_tool_error = true;
            }

            // Ghi nhận functionResponse cho ID tương ứng
            if (call_id[0] != '\0') {
                char single_resp[512];
                int s_len = 0;
                const char *comma = (resp_offset > 0) ? "," : "";
                if (is_query) {
                    s_len = snprintf(single_resp, sizeof(single_resp),
                        "%s{\"id\":\"%s\",\"name\":\"%s\",\"response\":{\"status\":\"ok\",\"result\":\"%s\"}}",
                        comma, call_id, fn_name, result_msg
                    );
                } else if (already_ok) {
                    s_len = snprintf(single_resp, sizeof(single_resp),
                        "%s{\"id\":\"%s\",\"name\":\"%s\",\"response\":{\"status\":\"ok\",\"already_executed\":true,\"result\":\"Lệnh đã hoàn tất trước đó. Hãy xác nhận ngắn gọn bằng tiếng Việt và kết thúc lượt.\"}}",
                        comma, call_id, fn_name
                    );
                } else if (item_error) {
                    const char *err_text = already_err
                        ? "Thiết bị hiện đang ngoại tuyến hoặc không khả dụng"
                        : result_msg;
                    s_len = snprintf(single_resp, sizeof(single_resp),
                        "%s{\"id\":\"%s\",\"name\":\"%s\",\"response\":{\"status\":\"error_permanent\",\"do_not_retry\":true,\"result\":\"%s. TUYỆT ĐỐI KHÔNG gọi lại hàm, hãy đọc nguyên văn câu báo lỗi này bằng tiếng Việt ngay.\"}}",
                        comma, call_id, fn_name, err_text
                    );
                } else {
                    s_len = snprintf(single_resp, sizeof(single_resp),
                        "%s{\"id\":\"%s\",\"name\":\"%s\",\"response\":{\"status\":\"ok\",\"result\":\"%s. Hãy xác nhận ngắn gọn bằng tiếng Việt và kết thúc lượt.\"}}",
                        comma, call_id, fn_name, result_msg
                    );
                }
                if (s_len > 0 && resp_offset + (size_t)s_len < sizeof(func_responses_json)) {
                    memcpy(func_responses_json + resp_offset, single_resp, (size_t)s_len);
                    resp_offset += (size_t)s_len;
                    func_responses_json[resp_offset] = '\0';
                }
            }

            call_count++;
            obj_search = obj_end + 1;
        }

        if (call_count > 0 && all_already_ok && !has_query_tool && !has_tool_error && s_mute_response_audio) {
            ESP_LOGI(TAG, ">>> [SILENT DEDUP EXIT] Gemini lặp toolCall đã xong ở chế độ Im lặng -> Đóng sạch phiên WS không báo lỗi! <<<");
            invalidate_rx();
            if (s_tx_task_handle) {
                xTaskNotify(s_tx_task_handle, CLOUD_EVT_CANCEL, eSetBits);
            }
            return;
        }

        // Gửi toolResponse phản hồi cho Google Live API để hoàn tất giao thức
        // Kiến trúc Single-Writer TX: Copy vào s_pending_tool_resp và kích hoạt CLOUD_EVT_SEND_TOOL_RESP cho cloud_tx_task
        if (resp_offset > 0) {
            if (s_tool_resp_mutex && xSemaphoreTake(s_tool_resp_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                snprintf(s_pending_tool_resp, sizeof(s_pending_tool_resp),
                    "{\"toolResponse\":{\"functionResponses\":[%s]}}",
                    func_responses_json
                );
                xSemaphoreGive(s_tool_resp_mutex);
                if (s_tx_task_handle) {
                    xTaskNotify(s_tx_task_handle, CLOUD_EVT_SEND_TOOL_RESP, eSetBits);
                }
            }
        }

        // [SMART MUTE / VOICE FEEDBACK / MISSING DEVICE / QUERY / ERROR ALERT]
        gateway_device_state_t st_snap;
        gateway_state_get(&st_snap);
        bool setting_voice = gateway_state_get_tool_voice_feedback();
        bool missing_dev = stt_mentions_missing_device(s_last_stt_text, &st_snap);
        bool need_voice = has_query_tool || has_tool_error || setting_voice || missing_dev;

        if (need_voice) {
            s_mute_response_audio = false; // Mở loa khi tra cứu, khi lỗi, khi bật phản hồi, hoặc câu ghép nhắc thiết bị không có
            expecting_first_chunk = true;
            ESP_LOGW(TAG, ">>> [TOOL VOICE ACTIVE] Mở loa phản hồi (Query:%d, Error:%d, Setting:%d, MissingDev:%d) <<<",
                     has_query_tool, has_tool_error, setting_voice, missing_dev);
        } else {
            // Mặc định: Điều khiển thiết bị thành công -> Giữ loa 100% im lặng, chờ turnComplete kết thúc lượt
            s_mute_response_audio = true;
            ESP_LOGI(TAG, ">>> [LOCAL-SYNC SILENT EXIT] Lệnh điều khiển thành công -> Mute loa, chờ turnComplete... <<<");
            audio_hal_stop_playback();
            audio_hal_set_turn_active(false);
        }
        s_current_state = AI_STATE_WAITING_POST_TOOL_SPEECH;

        // Safeguard Timer: 6s khi cần phát loa phản hồi, 4s khi im lặng chờ turnComplete
        if (s_session_timer) {
            uint32_t tool_wait_ms = !s_mute_response_audio ? 6000 : 4000;
            xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(tool_wait_ms), 0);
            xTimerStart(s_session_timer, 0);
        }
    }

    // 4.2 Đồng bộ trạng thái Server VAD (ACTIVITY_START / ACTIVITY_END) để không gửi đè audioStreamEnd sau khi Server đã chốt lượt
    if (strstr(json_string, "\"voiceActivity\"")) {
        if (strstr(json_string, "ACTIVITY_START")) {
            s_server_activity_started = true;
            s_server_activity_ended = false;
        } else if (strstr(json_string, "ACTIVITY_END")) {
            if (s_audio_sent_in_turn) {
                s_server_activity_ended = true;
                if (s_current_state == AI_STATE_RECORDING) {
                    ESP_LOGI(TAG, ">>> [SERVER VAD] Gemini chốt ACTIVITY_END -> Đóng mic ngay & chờ AI phản hồi/gọi Tool! <<<");
                    s_turn_ending = false;
                    s_current_state = AI_STATE_WAITING_AI;
                    expecting_first_chunk = true;
                    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
                        if (s_tx_audio_ringbuf) {
                            size_t dummy_sz;
                            uint8_t *dummy_it;
                            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
                            }
                        }
                        xSemaphoreGive(s_tx_rb_mutex);
                    }
                    if (s_session_timer) {
                        xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(RESPONSE_TIMEOUT_MS), 0);
                        xTimerStart(s_session_timer, 0);
                    }
                }
            }
        }
    }

    // 5. Fast-Path: Trích xuất Audio PCM (Base64) từ inlineData - ZERO MALLOC & ZERO HEAP CONTENTION
    const char *search_ptr = json_string;
    const char *inline_tag = NULL;
    bool contains_audio = false;
    while ((inline_tag = strstr(search_ptr, "\"inlineData\"")) != NULL) {
        contains_audio = true;
        const char *data_key = strstr(inline_tag, "\"data\"");
        if (!data_key) break;
        const char *colon = strchr(data_key + 6, ':');
        if (!colon) break;
        const char *val_start = strchr(colon, '\"');
        if (!val_start) break;
        val_start++;
        const char *val_end = strchr(val_start, '\"');
        if (!val_end || val_end <= val_start) break;
        size_t b64_len = val_end - val_start;
        search_ptr = val_end + 1;

        // Cập nhật trạng thái Gateway
        if (s_current_state == AI_STATE_WAITING_AI || s_current_state == AI_STATE_WAITING_POST_TOOL_SPEECH) {
            if (!s_mute_response_audio) {
                s_current_state = AI_STATE_SPEAKING;
            }
            if (!s_gen_complete_received && s_session_timer) {
                xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(CHUNK_TIMEOUT_MS), 0);
                xTimerReset(s_session_timer, 0);
            }
        } else if (s_current_state == AI_STATE_SPEAKING) {
            // Đang phát luồng âm thanh bình thường: Reset chunk watchdog timer 5s (trừ khi đã nhận generationComplete)
            if (!s_gen_complete_received && s_session_timer) {
                xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(CHUNK_TIMEOUT_MS), 0);
                xTimerReset(s_session_timer, 0);
            }
        } else if (s_current_state == AI_STATE_RECORDING) {
            ESP_LOGI(TAG, ">>> [SERVER VAD] Gemini phát hiện dứt câu sớm & bắt đầu trả lời! Dừng thu âm.");
            s_turn_ending = false;
            if (!s_mute_response_audio) {
                s_current_state = AI_STATE_SPEAKING;
            }
            expecting_first_chunk = true;
            if (!s_gen_complete_received && s_session_timer) {
                xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(CHUNK_TIMEOUT_MS), 0);
                xTimerReset(s_session_timer, 0);
            }
        } else {
            ESP_LOGD(TAG, "Dropping lingering audio chunk in state %d", s_current_state);
            continue;
        }

        if (s_current_state == AI_STATE_SPEAKING && !s_mute_response_audio) {
            int64_t decode_start = esp_timer_get_time();
            size_t req_pcm_size = (b64_len / 4) * 3 + 4;
            if (s_rx_pcm_buf && req_pcm_size <= RX_PCM_BUF_SIZE) {
                size_t pcm_len = 0;
                int ret = mbedtls_base64_decode(s_rx_pcm_buf, RX_PCM_BUF_SIZE, &pcm_len,
                                                (const unsigned char *)val_start, b64_len);
                if (ret == 0 && pcm_len > 0) {
                    pcm_len &= ~1;

                    // Áp dụng Headroom 80% (-2 dBFS) chống méo tiếng / rè loa MAX98357A
                    int16_t *samples = (int16_t *)s_rx_pcm_buf;
                    size_t num_samples = pcm_len / 2;
                    for (size_t i = 0; i < num_samples; i++) {
                        samples[i] = (int16_t)(((int32_t)samples[i] * 80) / 100);
                    }

                    if (stamp.epoch != rx_epoch() || s_current_state != AI_STATE_SPEAKING ||
                        s_mute_response_audio || !pcm_len) return;
                    uint32_t decode_us = (uint32_t)(esp_timer_get_time() - decode_start);
                    uint32_t queue_ms = (uint32_t)(decode_start / 1000) - stamp.received_ms;
                    if (expecting_first_chunk) {
                        // A cancellation may invalidate this turn while the old queue drains.
                        if (!audio_hal_wait_tx_flush() || stamp.epoch != rx_epoch() ||
                            s_current_state != AI_STATE_SPEAKING || s_mute_response_audio) return;
                        expecting_first_chunk = false;
                        audio_packets = audio_bytes = max_gap_ms = max_queue_ms = 0;
                        decode_max_us = dropped_bytes = 0;
                        audio_hal_start_buffering();
                    }
                    uint32_t gap_ms = audio_packets ? stamp.received_ms - last_audio_ms : 0;
                    last_audio_ms = stamp.received_ms;
                    if (gap_ms > max_gap_ms) max_gap_ms = gap_ms;
                    if (queue_ms > max_queue_ms) max_queue_ms = queue_ms;
                    if (decode_us > decode_max_us) decode_max_us = decode_us;
                    ++audio_packets;
                    audio_bytes += pcm_len;
                    size_t sent = audio_hal_play_chunk(s_rx_pcm_buf, pcm_len);
                    dropped_bytes += pcm_len - sent;
                    if (gap_ms >= 450 || queue_ms >= 150 || decode_us >= 50000 || sent != pcm_len) {
                        ESP_LOGW(TAG, "[LIVE_AUDIO_GAP] ws_gap_ms=%lu queue_ms=%lu decode_us=%lu pcm_ms=%u dropped=%u",
                                 (unsigned long)gap_ms, (unsigned long)queue_ms, (unsigned long)decode_us,
                                 (unsigned)(pcm_len / 48), (unsigned)(pcm_len - sent));
                    }
                } else {
                    ESP_LOGW(TAG, "[LIVE_AUDIO_DECODE] error=%d encoded=%u", ret, (unsigned)b64_len);
                }
            } else {
                ESP_LOGE(TAG, "Audio chunk too large for PCM buffer! req=%u, max=%u", (unsigned int)req_pcm_size, (unsigned int)RX_PCM_BUF_SIZE);
            }
        }
    }

    // 6. Xử lý kết thúc lượt nói từ Model
    bool is_turn_finished = false;
    bool has_turn_complete = false;

    // 6.1 Kiểm tra finishReason (STOP, SAFETY, MAX_TOKENS, RECITATION, v.v.)
    const char *finish_tag = strstr(json_string, "\"finishReason\"");
    if (finish_tag) {
        char reason_str[32] = {0};
        const char *val_start = strchr(finish_tag + 14, '\"');
        if (val_start) {
            val_start++;
            const char *val_end = strchr(val_start, '\"');
            if (val_end && val_end > val_start) {
                size_t rlen = val_end - val_start;
                if (rlen >= sizeof(reason_str)) rlen = sizeof(reason_str) - 1;
                memcpy(reason_str, val_start, rlen);
                reason_str[rlen] = '\0';
            }
        }
        ESP_LOGW(TAG, ">>> [FINISH REASON] Gemini ket thuc phan hoi do: %s <<<", reason_str[0] ? reason_str : "UNKNOWN");
        is_turn_finished = true;
    }

    // 6.2 Kiểm tra turnComplete linh hoạt (miễn nhiễm mọi khoảng trắng / xuống dòng)
    const char *tc_tag = strstr(json_string, "\"turnComplete\"");
    if (tc_tag) {
        const char *p = tc_tag + 14;
        while (*p == ' ' || *p == ':' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (strncmp(p, "true", 4) == 0) {
            has_turn_complete = true;
            is_turn_finished = true;
        }
    }

    // 6.3 Kiểm tra interrupted / generationComplete
    const char *intr_tag = strstr(json_string, "\"interrupted\"");
    if (intr_tag) {
        const char *p = intr_tag + 13;
        while (*p == ' ' || *p == ':' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (strncmp(p, "true", 4) == 0) {
            is_turn_finished = true;
        }
    }
    bool has_gen_complete = false;
    const char *gc_tag = strstr(json_string, "\"generationComplete\"");
    if (gc_tag) {
        const char *p = gc_tag + 20;
        while (*p == ' ' || *p == ':' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (strncmp(p, "true", 4) == 0) {
            has_gen_complete = true;
        }
    }

    // Nếu nhận generationComplete: true lúc đang phát loa (chưa có turnComplete):
    // Không ngắt ngay (tránh rơi gói audio cuối), chỉ hạ session timer xuống 1500ms làm cầu chì kết thúc êm nếu mất turnComplete
    if (has_gen_complete && !is_turn_finished && s_current_state == AI_STATE_SPEAKING) {
        s_gen_complete_received = true;
        if (s_session_timer) {
            xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(1500), 0);
            xTimerReset(s_session_timer, 0);
        }
    }

    // Nếu đang trong pha gọi hàm (EXECUTING_TOOL) hoặc đang chờ phản hồi thoại sau hàm (WAITING_POST_TOOL_SPEECH):
    // Bỏ qua generationComplete đơn lẻ, CHỈ chấp nhận turnComplete: true chính thức kết thúc toàn bộ lượt!
    if (s_current_state == AI_STATE_EXECUTING_TOOL) {
        is_turn_finished = false;
    } else if (s_current_state == AI_STATE_WAITING_POST_TOOL_SPEECH) {
        if (!s_tool_resp_tx_done || (esp_timer_get_time() / 1000 - s_tool_resp_sent_ms) < 350) {
            // Chặn mọi turnComplete/generationComplete đến trước khi toolResponse thực sự gửi xong + 350ms (cả Mute & No-Mute)
            is_turn_finished = false;
        } else if (has_gen_complete && !has_turn_complete) {
            if (s_mute_response_audio) {
                // Chế độ Im lặng: generationComplete sau toolResponse nghĩa là đã hoàn tất phản hồi ngầm -> đóng lượt ngay
                is_turn_finished = true;
            } else {
                is_turn_finished = false;
                s_gen_complete_received = true;
                if (s_session_timer) {
                    xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(1500), 0);
                    xTimerReset(s_session_timer, 0);
                }
            }
        } else if (!has_turn_complete) {
            is_turn_finished = false;
        }
    }

    if (is_turn_finished && s_current_state != AI_STATE_IDLE) {
        if (s_current_state == AI_STATE_SPEAKING && !expecting_first_chunk && audio_packets) {
            ESP_LOGI(TAG, "[LIVE_AUDIO_SUMMARY] chunks=%lu pcm_ms=%lu max_ws_gap_ms=%lu max_queue_ms=%lu max_decode_us=%lu dropped=%lu",
                     (unsigned long)audio_packets, (unsigned long)(audio_bytes / 48), (unsigned long)max_gap_ms,
                     (unsigned long)max_queue_ms, (unsigned long)decode_max_us, (unsigned long)dropped_bytes);
        }
        ESP_LOGI(TAG, "Model turn complete. Waiting for next user input...");
        bool was_muted = s_mute_response_audio;
        s_current_state = AI_STATE_IDLE;
        reset_turn_flags(true);
        if (s_session_timer) {
            xTimerStop(s_session_timer, 0);
        }
        if (!was_muted) {
            audio_hal_force_start_playing();
        }
        audio_hal_set_turn_active(false);
    }

    // 7. Log toan bo sieu du lieu (Metadata / Event) co y nghia tu Google (bo qua heartbeat rong {} ke ca co khoang trang/xuong dong)
    if (!contains_audio && !text_source && !stt_tag && !strstr(json_string, "\"setupComplete\"")) {
        bool has_meaningful_content = false;
        for (const char *p = json_string; *p != '\0'; p++) {
            if (*p != '{' && *p != '}' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
                has_meaningful_content = true;
                break;
            }
        }
        if (has_meaningful_content &&
            !strstr(json_string, "\"serverContent\":{}") &&
            !strstr(json_string, "\"serverContent\": {}")) {
            char preview_buf[256];
            size_t slen = strlen(json_string);
            if (slen >= sizeof(preview_buf)) slen = sizeof(preview_buf) - 1;
            memcpy(preview_buf, json_string, slen);
            preview_buf[slen] = '\0';
            ESP_LOGI(TAG, "Gemini Server Event: %s", preview_buf);
        }
    }
}
static inline void clamp_prompt_len(int *p_len) {
    if (*p_len < 0) {
        *p_len = 0;
    } else if (*p_len >= 4096) {
        *p_len = 4095;
    }
}

static void send_setup_frame(void) {
    if (ws_client && s_is_ws_connected) {
        s_setup_complete = false;

        gateway_device_state_t st;
        gateway_state_get(&st);
        s_setup_reg_mask = (st.dimmer_registered ? 1 : 0) |
                           (st.relay_registered ? 2 : 0) |
                           (st.sensor_registered ? 4 : 0);

        char *prompt_buf = (char *)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!prompt_buf) prompt_buf = (char *)malloc(4096);
        char *setup_buf = (char *)heap_caps_malloc(8192, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!setup_buf) setup_buf = (char *)malloc(8192);

        if (!prompt_buf || !setup_buf) {
            ESP_LOGE(TAG, "Failed to allocate memory for Setup Frame!");
            if (prompt_buf) free(prompt_buf);
            if (setup_buf) free(setup_buf);
            return;
        }

        int p_len = snprintf(prompt_buf, 4096,
            "VAI TRÒ: Bạn là Cherry — trợ lý giọng nói AI thông minh, thân thiện trên Gateway Nhà Thông Minh ESP32 (mạng Thread Mesh), luôn giao tiếp bằng TIẾNG VIỆT tự nhiên. "
            "THIẾT BỊ ĐÃ GHÉP NỐI TRONG NHÀ: "
        );
        clamp_prompt_len(&p_len);

        int dev_idx = 1;
        if (st.dimmer_registered) {
            p_len += snprintf(prompt_buf + p_len, 4096 - p_len,
                "%d. Đèn chiếu sáng điều chỉnh độ sáng (Dimmer); ",
                dev_idx++
            );
            clamp_prompt_len(&p_len);
        }
        if (st.relay_registered) {
            p_len += snprintf(prompt_buf + p_len, 4096 - p_len,
                "%d. Công tắc điện (Relay); ",
                dev_idx++
            );
            clamp_prompt_len(&p_len);
        }
        if (st.sensor_registered) {
            p_len += snprintf(prompt_buf + p_len, 4096 - p_len,
                "%d. Cảm biến nhiệt độ & độ ẩm (DHT11); ",
                dev_idx++
            );
            clamp_prompt_len(&p_len);
        }
        if (dev_idx == 1) {
            p_len += snprintf(prompt_buf + p_len, 4096 - p_len,
                "Hiện chưa có thiết bị nào được ghép nối. "
            );
            clamp_prompt_len(&p_len);
        }

        p_len += snprintf(prompt_buf + p_len, 4096 - p_len,
            "THIẾT BỊ KHÔNG CÓ TRONG NHÀ: %s%s%sQuạt, tivi, điều hòa, bình nóng lạnh, máy bơm. "
            "QUY TẮC HOẠT ĐỘNG: "
            "1. TRỢ LÝ ĐA NĂNG: Khi người dùng trò chuyện, hỏi đáp kiến thức, khoa học, đời sống, tính toán, dịch thuật hay tư vấn: trả lời thông minh, chính xác, súc tích và dễ nghe qua loa (thường 1-4 câu, trừ khi người dùng yêu cầu giải thích chi tiết), không gọi hàm. "
            "2. TRA CỨU TRẠNG THÁI & CẢM BIẾN THỜI GIAN THỰC: BẮT BUỘC gọi hàm 'get_device_status' mỗi khi người dùng hỏi nhiệt độ, độ ẩm phòng, đèn/công tắc đang bật hay tắt, độ sáng bao nhiêu, hoặc thiết bị nào đang trực tuyến/ngoại tuyến. Tuyệt đối không tự đoán hay dùng lại số liệu từ lượt trước. "
            "3. ĐIỀU KHIỂN THIẾT BỊ LINH HOẠT: Hiểu các cách nói tự nhiên và âm gần giống tiếng Việt (như 'bật/mở/tắt đèn', 'cho đèn sáng 50%%', 'bật/tắt công tắc', 'tắt hết các thiết bị'). Chỉ gọi 'control_dimmer' cho đèn/ánh sáng và 'control_relay' cho công tắc. Khi điều khiển nhiều thiết bị cùng lúc, hãy gọi ĐỒNG THỜI các hàm tương ứng trong cùng một 'toolCall'. "
            "4. THIẾT BỊ KHÔNG CÓ & LỖI NGOẠI TUYẾN: Nếu người dùng yêu cầu thiết bị không có trong nhà (quạt, tivi, điều hòa, máy bơm...), trả lời ngắn gọn 'Nhà hiện không có thiết bị này.' (nếu nằm trong câu ghép với thiết bị có sẵn, vẫn điều khiển thiết bị có sẵn rồi nói rõ thiết bị kia không có). Khi 'toolResponse' trả về 'error_permanent' hoặc 'do_not_retry: true', dừng gọi hàm và thông báo ngay tình trạng ngoại tuyến/lỗi bằng tiếng Việt. "
            "5. SAU KHI GỌI HÀM ĐIỀU KHIỂN THÀNH CÔNG: Phản hồi cực ngắn bằng tiếng Việt (dưới 5 từ, ví dụ: 'Đã bật đèn.', 'Đã tắt hết thiết bị.') và kết thúc lượt ngay. "
            "6. HIỂU ÂM TIẾNG VIỆT KHI NHIỄU & ĐỊNH DẠNG: Người dùng luôn nói tiếng Việt. Các cụm lệnh ngắn 2-3 âm tiết thường bị nhận diện âm gần giống tiếng Anh, hãy hiểu đúng nghĩa tiếng Việt tương ứng để xử lý theo Quy tắc 3 và 4: 'But then' / 'bat den' / 'bud then' là 'bật đèn'; 'tat den' / 'that then' / 'top then' là 'tắt đèn'; 'bat cong tac' / 'tat cong tac' là 'bật/tắt công tắc'. Chỉ nói 'Tôi chưa nghe rõ, bạn nói lại giúp tôi nhé.' khi thực sự chỉ có tiếng ồn hoặc hoàn toàn không có ý nghĩa. Tuyệt đối không xuất thẻ XML, HTML, SSML hay ký tự định dạng.",
            !st.dimmer_registered ? "Đèn chiếu sáng; " : "",
            !st.relay_registered ? "Công tắc điện; " : "",
            !st.sensor_registered ? "Cảm biến DHT11; " : ""
        );
        if (p_len >= 4096) {
            ESP_LOGE(TAG, "Prompt buffer overflow! p_len=%d >= 4096", p_len);
        }
        clamp_prompt_len(&p_len);

        // Lắp ghép động tools_json sạch gọn (cấp phát PSRAM 2560 bytes)
        char *tools_json = (char *)heap_caps_malloc(2560, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!tools_json) tools_json = (char *)malloc(2560);
        if (tools_json) {
            static const char *decl_status =
                "{\"name\":\"get_device_status\",\"description\":\"Đọc trạng thái TRỰC TIẾP hiện tại của các thiết bị trong nhà (nhiệt độ, độ ẩm cảm biến DHT11; đèn và công tắc đang bật/tắt, độ sáng bao nhiêu, đang trực tuyến hay ngoại tuyến). BẮT BUỘC gọi hàm này mỗi khi người dùng hỏi nhiệt độ, độ ẩm hoặc trạng thái thiết bị.\",\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"target\":{\"type\":\"STRING\",\"description\":\"Đối tượng cần kiểm tra: 'all', 'sensor', 'dimmer', hoặc 'relay'.\"}}}}";
            static const char *decl_dimmer =
                ",{\"name\":\"control_dimmer\",\"description\":\"CHỈ dùng để điều khiển bóng đèn (bật đèn, tắt đèn, chỉnh độ sáng đèn). TUYỆT ĐỐI KHÔNG gọi hàm này khi người dùng nói công tắc, quạt hoặc thiết bị khác.\",\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"action\":{\"type\":\"STRING\",\"description\":\"Hành động: 'turn_on', 'turn_off', hoặc 'set_brightness'.\"},\"brightness\":{\"type\":\"INTEGER\",\"description\":\"Độ sáng từ 0 đến 100% khi action là set_brightness hoặc khi bật ở mức cụ thể.\"}},\"required\":[\"action\"]}}";
            static const char *decl_relay =
                ",{\"name\":\"control_relay\",\"description\":\"CHỈ dùng để điều khiển công tắc Relay (bật hoặc tắt công tắc điện). TUYỆT ĐỐI KHÔNG gọi hàm này cho đèn, quạt hoặc thiết bị khác.\",\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"action\":{\"type\":\"STRING\",\"description\":\"Hành động: 'turn_on' hoặc 'turn_off'.\"}},\"required\":[\"action\"]}}";

            snprintf(tools_json, 2560,
                     "\"tools\":[{\"functionDeclarations\":[%s%s%s]}],",
                     decl_status,
                     st.dimmer_registered ? decl_dimmer : "",
                     st.relay_registered ? decl_relay : "");
        }

        int setup_len = snprintf(setup_buf, 8192,
            "{\"setup\":{\"model\":\"models/gemini-4-live\",\"generationConfig\":{\"responseModalities\":[\"AUDIO\"],\"speechConfig\":{\"languageCode\":\"vi-VN\"}},"
            "%s"
            "\"systemInstruction\":{\"parts\":[{\"text\":\"%s\"}]},"
            "\"realtimeInputConfig\":{\"automaticActivityDetection\":{\"disabled\":false,\"endOfSpeechSensitivity\":\"END_SENSITIVITY_LOW\",\"silenceDurationMs\":1200}},\"inputAudioTranscription\":{}}}",
            tools_json ? tools_json : "",
            prompt_buf
        );

        if (setup_len <= 0 || setup_len >= 8192) {
            ESP_LOGE(TAG, "Setup frame truncated/overflow! setup_len=%d (max 8191) -> Aborting send", setup_len);
            if (tools_json) free(tools_json);
            free(prompt_buf);
            free(setup_buf);
            return;
        }

        if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
            int sent = esp_websocket_client_send_text(ws_client, setup_buf, strlen(setup_buf), pdMS_TO_TICKS(4000));
            if (sent > 0) {
                s_setup_reg_mask = (st.dimmer_registered ? 1 : 0) |
                                   (st.relay_registered ? 2 : 0) |
                                   (st.sensor_registered ? 4 : 0);
            }
            xSemaphoreGive(ws_mutex);
        }
        ESP_LOGI(TAG, "Sent Dynamic Setup message (len: %d bytes, DIMMER=%d, RELAY=%d, DHT11=%d). Waiting for setupComplete...",
                 setup_len, st.dimmer_registered, st.relay_registered, st.sensor_registered);

        if (tools_json) free(tools_json);
        free(prompt_buf);
        free(setup_buf);
    }
}

static void stop_ws_client_safe(void) {
    esp_websocket_client_handle_t client_to_stop = NULL;
    if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (ws_client && (s_ws_task_active || s_is_ws_connected || s_is_ws_connecting)) {
            s_is_ws_stopping = true;
            client_to_stop = ws_client;
        }
        s_is_ws_connected = false;
        s_is_ws_connecting = false;
        s_setup_complete = false;
        s_last_disconnect_time_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
        xSemaphoreGive(ws_mutex);
    }

    if (client_to_stop) {
        // Giải phóng ws_mutex trước khi chờ esp_websocket_client_stop() để không block luồng khác
        esp_websocket_client_stop(client_to_stop);
        s_ws_rx_len = 0;
        if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(500)) == pdTRUE) {
            s_is_ws_stopping = false;
            s_last_disconnect_time_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
            xSemaphoreGive(ws_mutex);
        } else {
            s_is_ws_stopping = false;
        }
    }
}

static void enqueue_rx_json_message(void) {
    if (!s_ws_rx_buf || s_ws_rx_len == 0) {
        s_ws_rx_len = 0;
        return;
    }

    s_ws_rx_buf[s_ws_rx_len] = '\0';
    size_t msg_size = s_ws_rx_len + 1;
    s_frame_stamp.received_ms = (uint32_t)(esp_timer_get_time() / 1000);
    memcpy(s_ws_rx_buf + msg_size, &s_frame_stamp, sizeof(s_frame_stamp));
    msg_size += sizeof(s_frame_stamp);
    s_ws_rx_len = 0;

    if (!s_rx_json_ringbuf) {
        return;
    }

    // Đẩy ngay chuỗi JSON hoàn chỉnh sang Consumer (Core 1), không giữ chân websocket_task (Core 0)
    // Timeout pdMS_TO_TICKS(1500). Nếu đầy, chỉ drop và log cảnh báo chứ TUYỆT ĐỐI KHÔNG tự sát gọi recover_from_ws_failure
    if (xRingbufferSend(s_rx_json_ringbuf, (void *)s_ws_rx_buf, msg_size, pdMS_TO_TICKS(1500)) != pdTRUE) {
        ESP_LOGW(TAG, "RX JSON RingBuffer full/timeout (%u bytes) -> Dropped message (no suicide)",
                 (unsigned int)msg_size);
    }
}

static void websocket_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
    switch (event_id) {
    case WEBSOCKET_EVENT_BEGIN:
        __atomic_store_n(&s_ws_failure_handled, false, __ATOMIC_RELEASE);
        s_ws_rx_len = 0;
        s_ws_task_active = true;
        break;

    case WEBSOCKET_EVENT_BEFORE_CONNECT:
        s_is_ws_connecting = true;
        break;

    case WEBSOCKET_EVENT_CONNECTED:
        __atomic_add_fetch(&s_rx_connection, 1, __ATOMIC_RELEASE);
        ESP_LOGI(TAG, ">>> WEBSOCKET_EVENT_CONNECTED <<<");
        s_is_ws_connected = true;
        s_is_ws_connecting = false;
        // Kiến trúc Single-Writer TX: Gửi CLOUD_EVT_WS_CONNECTED tới cloud_tx_task để cloud_tx_task gửi setup frame
        if (s_tx_task_handle) {
            xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CONNECTED, eSetBits);
        }
        break;

    case WEBSOCKET_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "WEBSOCKET_EVENT_DISCONNECTED");
        recover_from_ws_failure("WEBSOCKET_EVENT_DISCONNECTED", false);
        break;

    case WEBSOCKET_EVENT_CLOSED:
        ESP_LOGW(TAG, "WEBSOCKET_EVENT_CLOSED");
        recover_from_ws_failure("WEBSOCKET_EVENT_CLOSED", false);
        break;

    case WEBSOCKET_EVENT_FINISH:
        ESP_LOGD(TAG, "WEBSOCKET_EVENT_FINISH");
        if (!s_is_ws_stopping && s_current_state != AI_STATE_IDLE) {
            recover_from_ws_failure("WEBSOCKET_EVENT_FINISH", false);
        } else {
            s_is_ws_connected = false;
            s_is_ws_connecting = false;
            s_setup_complete = false;
            s_ws_rx_len = 0;
        }
        s_ws_task_active = false;
        break;

    case WEBSOCKET_EVENT_ERROR:
        ESP_LOGE(TAG, "WEBSOCKET_EVENT_ERROR");
        // Driver esp_websocket_client sẽ tự gọi abort_connection -> WEBSOCKET_EVENT_DISCONNECTED & thoát task
        recover_from_ws_failure("WEBSOCKET_EVENT_ERROR", false);
        break;

    case WEBSOCKET_EVENT_DATA:
        if (s_is_ws_stopping || __atomic_load_n(&s_ws_failure_handled, __ATOMIC_ACQUIRE)) break;
        if (s_ws_rx_reset_req) {
            s_ws_rx_reset_req = false;
            s_ws_rx_len = 0;
        }
        if (data->op_code == 0x08) {
            uint16_t close_code = 0;
            char reason_buf[128] = {0};
            if (data->data_ptr && data->data_len >= 2) {
                close_code = (((uint8_t)data->data_ptr[0]) << 8) | ((uint8_t)data->data_ptr[1]);
                int rlen = data->data_len - 2;
                if (rlen > 0) {
                    if (rlen >= sizeof(reason_buf)) rlen = sizeof(reason_buf) - 1;
                    memcpy(reason_buf, data->data_ptr + 2, rlen);
                    reason_buf[rlen] = '\0';
                }
            }

            // Chốt chặn RFC 6455: Dù là Close Frame chuẩn (1000-4999) hay Close Frame giả mạo do lệch khung
            // (Invalid Code ngoài dải 1000-4999), driver esp_websocket_client đã chuyển sang WEBSOCKET_STATE_CLOSING.
            // Bắt buộc phục hồi trạng thái & hạ cờ bận ngay để không treo ở AI_EDGE_STATE_AI_RESPONDING!
            if (close_code < 1000 || close_code > 4999) {
                ESP_LOGW(TAG, "Phát hiện WebSocket CLOSE Frame giả mạo do lệch khung (Invalid Code: %u, Raw: '%s') -> Phục hồi & hạ cờ bận!",
                         close_code, reason_buf);
                recover_from_ws_failure("Frame Desync Invalid Close Code", true);
            } else {
                ESP_LOGE(TAG, ">>> WS CLOSE FRAME from Google: Code %u | Reason: '%s' <<<", close_code, reason_buf);
                recover_from_ws_failure("WS CLOSE FRAME from server", true);
            }
            break;
        }

        if (data->op_code == 0x09) {
            // Ping Frame
            break;
        }

        if ((data->op_code >= 0x03 && data->op_code <= 0x07) || data->op_code >= 0x0B) {
            ESP_LOGW(TAG, "Phát hiện WebSocket opcode không hợp lệ (0x%02X) -> Lệch khung! Phục hồi & đóng phiên.",
                     data->op_code);
            recover_from_ws_failure("Invalid WS Opcode (Frame Desync)", true);
            break;
        }

        if (data->data_ptr && data->data_len > 0) {
            // Reset timer ngay khi nhận khung dữ liệu mới từ Google (chỉ khi chưa có generationComplete)
            if (s_current_state == AI_STATE_SPEAKING && !s_gen_complete_received && s_session_timer &&
                (data->op_code == 0x01 || data->op_code == 0x02 || data->op_code == 0x00)) {
                xTimerReset(s_session_timer, 0);
            }
            if (data->payload_offset == 0) {
                // Chỉ reset & kiểm tra '{' khi bắt đầu message mới (không phải Continuation frame 0x00)
                if (data->op_code != 0x00) {
                    s_frame_stamp.epoch = rx_epoch();
                    s_frame_stamp.connection = __atomic_load_n(&s_rx_connection, __ATOMIC_ACQUIRE);
                    s_ws_rx_len = 0;
                    if (data->op_code == 0x01 || data->op_code == 0x02) {
                        bool valid_json_start = false;
                        for (int i = 0; i < data->data_len && i < 32; i++) {
                            char c = data->data_ptr[i];
                            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;
                            if (c == '{') valid_json_start = true;
                            break;
                        }
                        if (!valid_json_start) {
                            ESP_LOGE(TAG, ">>> [FRAME DESYNC GUARD] Đầu frame nhận được dữ liệu Base64/rác không phải JSON -> Hạ cờ bận & đóng phiên! <<<");
                            recover_from_ws_failure("Frame Desync Non-JSON Start", true);
                            break;
                        }
                    }
                }
            } else if (data->op_code != 0x00 && data->payload_offset != s_ws_rx_len) {
                ESP_LOGW(TAG, "WS payload offset mismatch! (Exp: %u, Got: %u) -> Phục hồi & đóng phiên!",
                         (unsigned int)s_ws_rx_len, (unsigned int)data->payload_offset);
                s_ws_rx_len = 0;
                recover_from_ws_failure("WS Payload Offset Mismatch", true);
                break;
            }
            
            if (s_ws_rx_buf && (s_ws_rx_len + data->data_len < WS_RX_BUF_SIZE)) {
                memcpy(s_ws_rx_buf + s_ws_rx_len, data->data_ptr, data->data_len);
                s_ws_rx_len += data->data_len;
            } else {
                ESP_LOGE(TAG, "s_ws_rx_buf overflow! (len: %u + inc: %u > max: %u) -> Phục hồi & đóng phiên!",
                         (unsigned int)s_ws_rx_len, (unsigned int)data->data_len, (unsigned int)WS_RX_BUF_SIZE);
                s_ws_rx_len = 0;
                recover_from_ws_failure("WS RX Buffer Overflow", true);
                break;
            }
            
            if (data->fin && (data->payload_offset + data->data_len >= data->payload_len)) {
                enqueue_rx_json_message();
            }
        } else if (data->fin && data->payload_len == 0 && s_ws_rx_len > 0 && data->op_code == 0x00) {
            enqueue_rx_json_message();
        }
        break;
    }
}

static void cloud_rx_process_task(void *arg) {
    ESP_LOGI(TAG, "Cloud RX Process Task Started on Core %d (Decoupled JSON Parse & PCM Base64 Decode).",
             xPortGetCoreID());

    while (1) {
        if (!s_rx_json_ringbuf) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        size_t item_size = 0;
        char *item = (char *)xRingbufferReceive(s_rx_json_ringbuf, &item_size, pdMS_TO_TICKS(20));
        if (!item) continue;
        if (item_size == sizeof(rx_stamp_t)) {
            rx_stamp_t end;
            memcpy(&end, item, sizeof(end));
            finish_disconnected_reply(end);
        } else if (item_size > sizeof(rx_stamp_t)) {
            rx_stamp_t stamp;
            size_t len = item_size - sizeof(stamp);
            memcpy(&stamp, item + len, sizeof(stamp));
            if (item[len-1] == 0 && stamp.connection == __atomic_load_n(&s_rx_connection, __ATOMIC_ACQUIRE) &&
                (stamp.epoch == rx_epoch() || strstr(item, "\"setupComplete\""))) {
                parse_server_message(item, stamp);
            }
        }
        vRingbufferReturnItem(s_rx_json_ringbuf, item);
    }
}

static void silent_cancel_unanswered_turn(void) {
    if (s_session_timer) {
        xTimerStop(s_session_timer, 0);
    }
    if (s_keep_alive_timer) {
        xTimerStop(s_keep_alive_timer, 0);
    }
    reset_turn_flags(true);
    invalidate_rx();
    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (s_tx_audio_ringbuf) {
            size_t dummy_sz;
            uint8_t *dummy_it;
            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
            }
        }
        xSemaphoreGive(s_tx_rb_mutex);
    }
    audio_hal_stop_playback();
    audio_hal_set_turn_active(false);
    // Đánh dấu IDLE trước khi đóng socket để callback DISCONNECTED không coi đây là lỗi giữa lượt.
    s_current_state = AI_STATE_IDLE;
    stop_ws_client_safe();
    ai_edge_stop_recording();
}

// Luồng truyền âm thanh độc lập & FSM Worker (Consumer):
// Tiếp nhận các cờ sự kiện điều khiển (Task Notification Bitmask) và stream âm thanh từ RingBuffer TX.
static void cloud_tx_task(void *arg) {
    int64_t activity_deadline_us = 0;
    uint32_t activity_turn = 0;
    ESP_LOGI(TAG, "Cloud TX Task Started (Dedicated Asynchronous Streaming & FSM Worker on Core %d).", xPortGetCoreID());

    while (1) {
        // 1. Kiểm tra và nhận tín hiệu điều khiển bất đồng bộ (Task Notification)
        // Chỉ dùng timeout 0 khi đang thực sự RECORDING; mọi trạng thái khác ngủ 50ms để tránh busy-spin 100% CPU Core 1
        uint32_t notify_bits = 0;
        BaseType_t got_notify = xTaskNotifyWait(0, 0xFFFFFFFF, &notify_bits,
            (s_current_state == AI_STATE_RECORDING) ? 0 : pdMS_TO_TICKS(50));

        if (got_notify == pdTRUE) {
            bool has_new_turn = ((notify_bits & CLOUD_EVT_START_TURN) != 0);

            // Xử lý ABORT trước WS_CLEANUP để tránh gọi stop_ws_client_safe() 2 lần
            if (notify_bits & CLOUD_EVT_ABORT) {
                if (has_new_turn) {
                    ESP_LOGW(TAG, "Worker handling CLOUD_EVT_ABORT with CLOUD_EVT_START_TURN -> Cleaning stale WS & preserving new turn...");
                    stop_ws_client_safe();
                    ulTaskNotifyValueClear(NULL, CLOUD_EVT_ABORT | CLOUD_EVT_WS_CLEANUP | CLOUD_EVT_TIMEOUT);
                    s_abort_handling = false;
                    s_abort_pending = false;
                } else {
                    s_abort_handling = true;
                    ESP_LOGW(TAG, "Worker handling CLOUD_EVT_ABORT (Stopping WebSocket & resetting FSM)...");
                    bool was_silent_tool_success = s_mute_response_audio;
                    if (s_session_timer) xTimerStop(s_session_timer, 0);
                    if (s_keep_alive_timer) xTimerStop(s_keep_alive_timer, 0);
                    reset_turn_flags(true);
                    invalidate_rx();
                    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                        if (s_tx_audio_ringbuf) {
                            size_t dummy_sz;
                            uint8_t *dummy_it;
                            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
                            }
                        }
                        xSemaphoreGive(s_tx_rb_mutex);
                    }
                    audio_hal_stop_playback();
                    audio_hal_set_turn_active(false);
                    stop_ws_client_safe();
                    ulTaskNotifyValueClear(NULL, CLOUD_EVT_ABORT | CLOUD_EVT_WS_CLEANUP | CLOUD_EVT_TIMEOUT);
                    int64_t now_err_ms = esp_timer_get_time() / 1000;
                    if (!was_silent_tool_success && (now_err_ms - s_last_error_sound_ms) >= 2000) {
                        s_last_error_sound_ms = now_err_ms;
                        audio_hal_play_error_sound();
                    }
                    ai_edge_stop_recording();
                    s_current_state = AI_STATE_IDLE;
                    s_abort_handling = false;
                    s_abort_pending = false;
                    continue;
                }
            }

            // Xử lý WS_CLEANUP (Đóng sạch socket bị lỗi/lệch khung hoặc invalidate Keep-Alive khi thêm/xóa thiết bị)
            if ((notify_bits & CLOUD_EVT_WS_CLEANUP) && !(notify_bits & CLOUD_EVT_ABORT)) {
                ESP_LOGW(TAG, "Worker handling CLOUD_EVT_WS_CLEANUP (Stopping broken/stale WS cleanly)...");
                stop_ws_client_safe();
                if (s_ws_reprewarm_needed && !(notify_bits & (CLOUD_EVT_ABORT | CLOUD_EVT_CANCEL | CLOUD_EVT_TIMEOUT))) {
                    s_ws_reprewarm_needed = false;
                    vTaskDelay(pdMS_TO_TICKS(WS_RECONNECT_COOLDOWN_MS + 30));
                    ai_cloud_prewarm_session();
                }
                if (!(notify_bits & (CLOUD_EVT_ABORT | CLOUD_EVT_TIMEOUT | CLOUD_EVT_CANCEL | CLOUD_EVT_START_TURN | CLOUD_EVT_COMMIT_TURN))) {
                    continue;
                }
            }

            // Xử lý WS_CONNECTED: Single-Writer gửi Setup Frame
            if (notify_bits & CLOUD_EVT_WS_CONNECTED) {
                ESP_LOGI(TAG, "Worker handling CLOUD_EVT_WS_CONNECTED (Sending Setup Frame from cloud_tx_task)...");
                send_setup_frame();
            }

            // Xử lý SEND_TOOL_RESP: Single-Writer gửi toolResponse
            if (notify_bits & CLOUD_EVT_SEND_TOOL_RESP) {
                char resp_copy[1536] = {0};
                if (s_tool_resp_mutex && xSemaphoreTake(s_tool_resp_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                    strncpy(resp_copy, s_pending_tool_resp, sizeof(resp_copy) - 1);
                    xSemaphoreGive(s_tool_resp_mutex);
                }
                if (resp_copy[0] != '\0' && ws_client && s_is_ws_connected) {
                    bool send_failed = false;
                    if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
                        int sent = esp_websocket_client_send_text(ws_client, resp_copy, strlen(resp_copy), pdMS_TO_TICKS(4000));
                        if (sent > 0) {
                            s_tool_resp_sent_ms = esp_timer_get_time() / 1000;
                            s_tool_resp_tx_done = true;
                            ESP_LOGI(TAG, ">>> [SINGLE-WRITER TX] Sent toolResponse to Gemini Live <<<");
                        } else {
                            ESP_LOGW(TAG, "Failed to send toolResponse (sent=%d)", sent);
                            send_failed = true;
                        }
                        xSemaphoreGive(ws_mutex);
                    }
                    if (send_failed) {
                        ai_cloud_abort();
                    }
                }
            }

            // Xử lý TIMEOUT từ Software Timer
            if ((notify_bits & CLOUD_EVT_TIMEOUT) && s_timeout_generation == s_turn_generation) {
                if (has_new_turn) {
                    ESP_LOGW(TAG, "Stale CLOUD_EVT_TIMEOUT arrived with CLOUD_EVT_START_TURN -> Cleaning stale WS & preserving new turn...");
                    stop_ws_client_safe();
                } else {
                    if (s_current_state == AI_STATE_SPEAKING) {
                        if (!s_gen_complete_received) {
                            // Late audio from a stalled stream must not reach the next turn.
                            recover_from_ws_failure("Reply audio timeout", true);
                            continue;
                        }
                        ESP_LOGI(TAG, "Generation finished, turnComplete grace period expired");
                        s_current_state = AI_STATE_IDLE;
                        reset_turn_flags(true);
                        // KHÔNG gọi ai_edge_stop_recording() để loa phát hết Jitter Buffer rồi ai_edge tự về IDLE_WAKEWORD
                        if (s_session_timer) xTimerStop(s_session_timer, 0);
                        audio_hal_force_start_playing();
                        audio_hal_set_turn_active(false);
                        if (s_is_ws_connected && s_setup_complete && s_keep_alive_timer) {
                            xTimerStop(s_keep_alive_timer, 0);
                            xTimerStart(s_keep_alive_timer, 0);
                        }
                        continue;
                    }
                    if (s_current_state == AI_STATE_WAITING_AI || s_current_state == AI_STATE_WAITING_POST_TOOL_SPEECH) {
                        ESP_LOGI(TAG, "[CLOUD NO RESPONSE] Hết thời gian chờ phản hồi -> Hủy êm và trở về nghe wake word.");
                        ESP_LOGW(TAG, "[LIVE_TIMEOUT] turn=%lu pcm=%lu stt=%d server_start=%d server_end=%d", (unsigned long)s_turn_generation, (unsigned long)s_pcm_bytes_sent, s_stt_seen, s_server_activity_started, s_server_activity_ended);
                        silent_cancel_unanswered_turn();
                        continue;
                    }
                }
            }

            // Xử lý CANCEL (Khớp lệnh cục bộ Model 2, No-Speech hoặc Silent Dedup Exit) -> Thoát êm đẹp không kêu lỗi
            if (notify_bits & CLOUD_EVT_CANCEL) {
                if (has_new_turn) {
                    ESP_LOGW(TAG, "Stale CLOUD_EVT_CANCEL arrived with CLOUD_EVT_START_TURN -> Closing old WS & preserving new turn...");
                    stop_ws_client_safe();
                } else {
                    ESP_LOGI(TAG, "Worker handling CLOUD_EVT_CANCEL (Local match / no-speech / silent dedup)...");
                    bool audio_was_sent = s_audio_sent_in_turn;
                    if (s_session_timer) xTimerStop(s_session_timer, 0);
                    invalidate_rx();
                    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                        if (s_tx_audio_ringbuf) {
                            size_t dummy_sz;
                            uint8_t *dummy_it;
                            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
                            }
                        }
                        xSemaphoreGive(s_tx_rb_mutex);
                    }
                    reset_turn_flags(true);
                    // Chỉ giữ kết nối ngầm 15s nếu chưa gửi audio nào; nếu đã gửi audio phải đóng WS để làm sạch phiên server
                    if (!audio_was_sent && s_is_ws_connected && s_setup_complete && s_keep_alive_timer) {
                        xTimerStop(s_keep_alive_timer, 0);
                        xTimerStart(s_keep_alive_timer, 0);
                    } else {
                        if (audio_was_sent) {
                            ESP_LOGW(TAG, "Cancel after audio was sent -> Closing WebSocket to clean server session.");
                        }
                        stop_ws_client_safe();
                        ai_edge_stop_recording();
                    }
                    s_current_state = AI_STATE_IDLE;
                    continue;
                }
            }

            // Xử lý KEEP_ALIVE_EXP
            if (notify_bits & CLOUD_EVT_KEEP_ALIVE_EXP) {
                if (s_current_state == AI_STATE_IDLE && !s_turn_ending) {
                    ESP_LOGI(TAG, ">>> [KEEP-ALIVE EXPIRED] Hết 15s không có câu lệnh mới -> Đóng WebSocket an toàn từ Worker Task. <<<");
                    stop_ws_client_safe();
                    continue;
                }
            }

            // Xử lý START_TURN: Đã được start_turn() chuyển AI_STATE_BUFFERING. TUYỆT ĐỐI KHÔNG xả s_tx_audio_ringbuf ở đây!
            if (notify_bits & CLOUD_EVT_START_TURN) {
                s_tx_pcm_len = 0;
                s_tx_pcm_first_ms = 0;
            }

            // Xử lý COMMIT_TURN: Chỉ chuyển từ BUFFERING sang RECORDING (chặn thông báo trễ)
            if (notify_bits & CLOUD_EVT_COMMIT_TURN) {
                if (s_current_state == AI_STATE_BUFFERING) {
                    s_current_state = AI_STATE_RECORDING;
                }
            }

            // Xử lý END_TURN: Chỉ đặt s_turn_ending khi đang BUFFERING hoặc RECORDING
            if (notify_bits & CLOUD_EVT_END_TURN) {
                if (s_current_state == AI_STATE_BUFFERING) {
                    s_current_state = AI_STATE_RECORDING;
                }
                if (s_current_state == AI_STATE_RECORDING) {
                    s_turn_ending = true;
                }
            }
        }

        // Only the TX worker owns this deadline. Check after processing abort,
        // cancel and new-turn notifications. Never cut short a reply or tool call.
        if (activity_deadline_us) {
            if (activity_turn != s_turn_generation || s_current_state != AI_STATE_WAITING_AI ||
                !expecting_first_chunk || s_server_activity_started || s_server_activity_ended ||
                s_stt_seen || s_tool_call_count || s_abort_pending || s_abort_handling) {
                activity_deadline_us = 0;
            } else if (esp_timer_get_time() >= activity_deadline_us) {
                activity_deadline_us = 0;
                ESP_LOGW(TAG, "[LIVE_NO_ACTIVITY] turn=%lu pcm=%lu wait_ms=%d",
                         (unsigned long)activity_turn, (unsigned long)s_pcm_bytes_sent, LIVE_ACTIVITY_GRACE_MS);
                silent_cancel_unanswered_turn();
                continue;
            }
        }

        // 2. Khi ở trạng thái rảnh (IDLE) và không có lượt đang dứt:
        if (s_current_state == AI_STATE_IDLE && !s_turn_ending) {
            if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
                if (s_tx_audio_ringbuf) {
                    size_t dummy_size = 0;
                    uint8_t *dummy_item = NULL;
                    while ((dummy_item = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_size, 0)) != NULL) {
                        vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_item);
                    }
                }
                xSemaphoreGive(s_tx_rb_mutex);
            }
            continue;
        }

        // 3. Nếu KHÔNG phải AI_STATE_RECORDING (BUFFERING, WAITING_AI, EXECUTING_TOOL, WAITING_POST_TOOL_SPEECH, SPEAKING) -> continue ngay!
        if (s_current_state != AI_STATE_RECORDING) {
            s_tx_pcm_len = 0;
            s_tx_pcm_first_ms = 0;
            continue;
        }

        // 4. Khi đang ghi âm (RECORDING) hoặc đang chờ xả hết âm thanh (turn ending):
        if (!s_is_ws_connected || !s_setup_complete) {
            ai_cloud_prewarm_session();

            int wait_ticks = 0;
            bool aborted_or_cancelled = false;
            while ((!s_is_ws_connected || !s_setup_complete) &&
                   wait_ticks < 50 &&
                   (s_current_state == AI_STATE_RECORDING || s_turn_ending) &&
                   !s_abort_handling && !s_abort_pending) {
                if (!s_is_ws_connected && !s_is_ws_connecting && !s_is_ws_stopping && !s_ws_task_active) {
                    ai_cloud_prewarm_session();
                }

                uint32_t wait_bits = 0;
                if (xTaskNotifyWait(0, 0xFFFFFFFF, &wait_bits, pdMS_TO_TICKS(100)) == pdTRUE) {
                    if (wait_bits & CLOUD_EVT_ABORT) {
                        aborted_or_cancelled = true;
                        if (s_tx_task_handle) {
                            xTaskNotify(s_tx_task_handle, CLOUD_EVT_ABORT, eSetBits);
                        }
                        break;
                    }
                    if (wait_bits & CLOUD_EVT_CANCEL) {
                        aborted_or_cancelled = true;
                        if (s_tx_task_handle) {
                            xTaskNotify(s_tx_task_handle, CLOUD_EVT_CANCEL, eSetBits);
                        }
                        break;
                    }
                    if (wait_bits & CLOUD_EVT_WS_CLEANUP) {
                        ESP_LOGW(TAG, "Worker handling CLOUD_EVT_WS_CLEANUP during connection wait...");
                        stop_ws_client_safe();
                        s_ws_reprewarm_needed = false;
                        vTaskDelay(pdMS_TO_TICKS(WS_RECONNECT_COOLDOWN_MS + 30));
                        ai_cloud_prewarm_session();
                    }
                    if (wait_bits & CLOUD_EVT_END_TURN) {
                        if (s_current_state == AI_STATE_RECORDING) {
                            s_turn_ending = true;
                        }
                    }
                    if (wait_bits & CLOUD_EVT_WS_CONNECTED) {
                        send_setup_frame();
                    }
                }
                wait_ticks++;
            }

            if (aborted_or_cancelled || s_abort_pending || s_abort_handling) {
                continue;
            }

            if (s_current_state == AI_STATE_IDLE && !s_turn_ending) {
                ESP_LOGI(TAG, "Turn cancelled or finished during connection wait. Exiting cleanly.");
                continue;
            }

            if (!s_is_ws_connected || !s_setup_complete) {
                ESP_LOGE(TAG, "WebSocket connection failed or setup timeout! Aborting turn...");
                ai_cloud_abort();
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
        }

        if (s_current_state == AI_STATE_IDLE && !s_turn_ending) {
            continue;
        }

        // 4.5 Nếu Edge AI đã xác định chắc chắn câu lệnh cho thiết bị chưa đăng ký hoặc ngoại tuyến:
        // Gửi trực tiếp clientContent tiếng Việt (không xả raw audio để tránh STT nghe nhầm).
        if (s_pending_direct_text_turn && s_direct_text_prompt[0] != '\0') {
            bool text_sent = false;
            if (s_tx_json_buf && ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
                if (ws_client && s_is_ws_connected && s_setup_complete) {
                    int json_len = snprintf(s_tx_json_buf, TX_JSON_BUF_SIZE,
                        "{\"clientContent\":{\"turns\":[{\"role\":\"user\",\"parts\":[{\"text\":\"%s\"}]}],\"turnComplete\":true}}",
                        s_direct_text_prompt);
                    if (json_len > 0 && json_len < TX_JSON_BUF_SIZE) {
                        int sent = esp_websocket_client_send_text(ws_client, s_tx_json_buf, json_len, pdMS_TO_TICKS(4000));
                        if (sent > 0) {
                            text_sent = true;
                            ESP_LOGI(TAG, ">>> [DIRECT TEXT TURN] Sent unmet command context to Gemini Live (%d bytes) <<<", json_len);
                        } else {
                            ESP_LOGW(TAG, "Failed to send direct clientContent text (sent=%d)", sent);
                        }
                    }
                }
                xSemaphoreGive(ws_mutex);
            }
            s_pending_direct_text_turn = false;
            s_direct_text_prompt[0] = '\0';
            s_turn_ending = false;
            if (text_sent) {
                s_current_state = AI_STATE_WAITING_AI;
                expecting_first_chunk = true;
                if (s_session_timer) {
                    xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(RESPONSE_TIMEOUT_MS), 0);
                    xTimerStart(s_session_timer, 0);
                }
            } else if (!s_abort_pending && !s_abort_handling) {
                ai_cloud_abort();
            }
            continue;
        }

        // 5. Gom gói PCM 180ms (5760 bytes) vào s_tx_pcm_buf (PSRAM) để giảm tần suất xung Wi-Fi TX
        bool drained = false;
        if (s_tx_pcm_buf && s_tx_pcm_len < TX_PCM_BATCH_BYTES) {
            size_t space = (TX_PCM_BATCH_BYTES - s_tx_pcm_len) & ~1;
            if (space >= 2 && s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                while (space >= 2) {
                    size_t rcv_sz = 0;
                    uint8_t *it = (uint8_t *)xRingbufferReceiveUpTo(s_tx_audio_ringbuf, &rcv_sz, 0, space);
                    if (!it || rcv_sz == 0) {
                        drained = s_turn_ending;
                        if (it) vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)it);
                        break;
                    }
                    size_t copy_len = rcv_sz & ~1;
                    if (copy_len == 0) {
                        vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)it);
                        break;
                    }
                    if (s_tx_pcm_len == 0) {
                        s_tx_pcm_first_ms = esp_timer_get_time() / 1000;
                    }
                    memcpy(s_tx_pcm_buf + s_tx_pcm_len, it, copy_len);
                    s_tx_pcm_len += copy_len;
                    space -= copy_len;
                    vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)it);
                }
                xSemaphoreGive(s_tx_rb_mutex);
            }
        }

        int64_t now_tx_ms = esp_timer_get_time() / 1000;
        bool should_flush = (s_tx_pcm_len >= TX_PCM_BATCH_BYTES) ||
                            (s_tx_pcm_len > 0 && s_turn_ending) ||
                            (s_tx_pcm_len > 0 && s_tx_pcm_first_ms > 0 && (now_tx_ms - s_tx_pcm_first_ms >= 200));

        if (should_flush) {
            // Keep raw PCM intact across mutex contention. Apply gain only once.
            if (!ws_mutex || xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(100)) != pdTRUE) continue;
            if (s_current_state != AI_STATE_RECORDING || !s_tx_pcm_len) {
                xSemaphoreGive(ws_mutex);
                continue;
            }
            size_t flush_len = s_tx_pcm_len;
            // Khuếch đại thích ứng có trần an toàn cho STT tiếng Việt (nhắm đỉnh ~14000 khi có tiếng nói, tối đa x6; giữ nền yên < 180 ở tối đa x2)
            int16_t *pcm = (int16_t *)s_tx_pcm_buf;
            size_t num_samples = flush_len / sizeof(int16_t);
            int32_t batch_peak = 0;
            for (size_t i = 0; i < num_samples; i++) {
                int32_t a = (pcm[i] < 0) ? -(int32_t)pcm[i] : (int32_t)pcm[i];
                if (a > batch_peak) batch_peak = a;
            }
            float tx_gain = 2.0f;
            if (batch_peak >= 180) {
                tx_gain = 14000.0f / (float)batch_peak;
                if (tx_gain > 6.0f) tx_gain = 6.0f;
                if (tx_gain < 1.0f) tx_gain = 1.0f;
            }
            for (size_t i = 0; i < num_samples; i++) {
                int32_t scaled = (int32_t)((float)pcm[i] * tx_gain);
                if (scaled > 32000) scaled = 32000;
                else if (scaled < -32000) scaled = -32000;
                pcm[i] = (int16_t)scaled;
            }

            bool audio_send_failed = true;
            if (ws_client && s_is_ws_connected && s_setup_complete) {
                if (s_tx_base64_buf && s_tx_json_buf) {
                    size_t base64_len = 0;
                    if (mbedtls_base64_encode(s_tx_base64_buf, TX_BASE64_BUF_SIZE - 1, &base64_len, s_tx_pcm_buf, flush_len) == 0) {
                        s_tx_base64_buf[base64_len] = '\0';

                        int json_len = snprintf(s_tx_json_buf, TX_JSON_BUF_SIZE,
                                 "{\"realtimeInput\":{\"audio\":{\"mimeType\":\"audio/pcm;rate=16000\",\"data\":\"%s\"}}}",
                                 (char *)s_tx_base64_buf);

                        if (json_len > 0 && json_len < TX_JSON_BUF_SIZE) {
                            int sent = esp_websocket_client_send_text(ws_client, s_tx_json_buf, json_len, pdMS_TO_TICKS(4000));
                            if (sent == json_len) {
                                audio_send_failed = false;
                                s_pcm_bytes_sent += flush_len;
                                s_audio_sent_in_turn = true;
                            } else {
                                ESP_LOGW(TAG, "Audio send_text poll timeout or write fail (sent=%d)", sent);
                                audio_send_failed = true;
                            }
                        }
                    }
                }
            }
            xSemaphoreGive(ws_mutex);

            s_tx_pcm_len = 0;
            s_tx_pcm_first_ms = 0;

            if (audio_send_failed && s_current_state == AI_STATE_RECORDING) {
                ESP_LOGE(TAG, "[LIVE_TX_FAILED] turn=%lu pcm=%lu", (unsigned long)s_turn_generation, (unsigned long)s_pcm_bytes_sent);
                if (!s_abort_pending && !s_abort_handling) {
                    ai_cloud_abort();
                }
                continue;
            }

            // Giãn nhịp gửi gói 180ms để không làm tràn hàng đợi TCP_SND_BUF (43.2KB) trên Mobile Hotspot
            vTaskDelay(pdMS_TO_TICKS(s_turn_ending ? 45 : 25));
        } else {
            // Flush the real audio once, after confirming the input queue is empty.
            if (drained && s_turn_ending && s_current_state == AI_STATE_RECORDING && s_tx_pcm_len == 0) {
                if (!s_audio_sent_in_turn) {
                    ESP_LOGW(TAG, ">>> [NO-AUDIO GUARD] Không gửi được âm thanh nào lên Cloud -> Hủy lượt. <<<");
                    silent_cancel_unanswered_turn();
                    continue;
                }

                if (s_abort_handling || s_abort_pending || !s_is_ws_connected) continue;
                ESP_LOGI(TAG, "[LIVE_END] turn=%lu pcm=%lu stt=%d",
                         (unsigned long)s_turn_generation, (unsigned long)s_pcm_bytes_sent, s_stt_seen);
                s_turn_ending = false;
                s_current_state = AI_STATE_WAITING_AI;
                expecting_first_chunk = true;

                if (s_server_activity_ended) {
                    ESP_LOGI(TAG, "Server VAD đã xác nhận ACTIVITY_END -> Bỏ qua audioStreamEnd dư thừa, chờ phản hồi AI...");
                    if (s_session_timer) {
                        xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(RESPONSE_TIMEOUT_MS), 0);
                        xTimerStart(s_session_timer, 0);
                    }
                } else {
                    bool end_sent = false;
                    if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(1000)) == pdTRUE) {
                        if (ws_client != NULL && s_is_ws_connected) {
                            const char *audio_stream_end_msg = "{\"realtimeInput\":{\"audioStreamEnd\":true}}";
                            int sent = esp_websocket_client_send_text(ws_client, audio_stream_end_msg, strlen(audio_stream_end_msg), pdMS_TO_TICKS(4000));
                            if (sent == (int)strlen(audio_stream_end_msg)) {
                                end_sent = true;
                                if (s_pcm_bytes_sent && s_pcm_bytes_sent <= LIVE_SHORT_PCM_LIMIT) {
                                    activity_turn = s_turn_generation;
                                    activity_deadline_us = esp_timer_get_time() + LIVE_ACTIVITY_GRACE_MS * 1000LL;
                                }
                                ESP_LOGI(TAG, "Sent audioStreamEnd:true (turn complete, all audio flushed). Waiting for AI response...");
                                if (s_session_timer && s_current_state == AI_STATE_WAITING_AI && expecting_first_chunk) {
                                    xTimerChangePeriod(s_session_timer, pdMS_TO_TICKS(RESPONSE_TIMEOUT_MS), 0);
                                    xTimerStart(s_session_timer, 0);
                                }
                            } else {
                                ESP_LOGE(TAG, "Failed to send audioStreamEnd! Aborting turn...");
                            }
                        } else {
                            ESP_LOGE(TAG, "WebSocket disconnected before sending audioStreamEnd! Aborting turn...");
                        }
                        xSemaphoreGive(ws_mutex);
                    } else {
                        ESP_LOGE(TAG, "Failed to take ws_mutex before sending audioStreamEnd! Aborting turn...");
                    }

                    if (!end_sent && !s_abort_pending && !s_abort_handling) {
                        ai_cloud_abort();
                    }
                }
            }
            // Nhường CPU khi TX RingBuffer đang tạm rỗng chờ mic để không làm đói cmd_infer_task và IDLE1
            if (s_current_state == AI_STATE_RECORDING) {
                vTaskDelay(pdMS_TO_TICKS(15));
            }
        }
    }
}

static void ws_keep_alive_timer_cb(TimerHandle_t xTimer) {
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_KEEP_ALIVE_EXP, eSetBits);
    }
}

void ai_cloud_prewarm_session(void) {
    // 1. Dừng bộ đếm Keep-Alive nếu đang chạy (người dùng gọi tiếp câu lệnh)
    if (s_keep_alive_timer) {
        xTimerStop(s_keep_alive_timer, 0);
    }

    if (s_is_ws_stopping) {
        ESP_LOGD(TAG, "WebSocket client is currently stopping. Skipping prewarm.");
        return;
    }

    // Rate-limit backoff: Chờ tối thiểu 300ms sau khi đứt kết nối / hủy trước khi cho phép kết nối lại (đủ giải phóng socket cũ)
    uint32_t now = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    if (s_last_disconnect_time_ms > 0 && (now - s_last_disconnect_time_ms < WS_RECONNECT_COOLDOWN_MS)) {
        ESP_LOGD(TAG, "WebSocket reconnect cooldown active (%lu ms remaining)...",
                 (unsigned long)(WS_RECONNECT_COOLDOWN_MS - (now - s_last_disconnect_time_ms)));
        return;
    }

    if (ws_mutex && xSemaphoreTake(ws_mutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (s_is_ws_stopping || s_is_ws_connecting || (s_current_state == AI_STATE_SPEAKING && !s_is_ws_connected)) {
            xSemaphoreGive(ws_mutex);
            return;
        }
        if (ws_client == NULL) {
            ESP_LOGI(TAG, "Initializing WebSocket connection to Gemini Live...");
            esp_websocket_client_config_t websocket_cfg = {
                .uri = GEMINI_WS_URL,
                .crt_bundle_attach = esp_crt_bundle_attach,
                .buffer_size = 24576, // 24KB (>16KB threshold -> cấp phát vào PSRAM, đọc trọn vẹn JSON Base64 chunk không phân mảnh)
                .task_stack = 8192,   // Stack 8KB cấp phát trong PSRAM (an toàn tuyệt đối cho TLS & mbedTLS handshake)
                .task_core_id_set = true,
                .task_core_id = 0,    // Ghim luồng WebSocket cố định vào Core 0 (Nhân Mạng)
                .task_prio = 6,
                .network_timeout_ms = 6000, // 6s: Đóng socket lỗi nhanh khi Mobile Hotspot rớt gói/nghẽn TCP
                .reconnect_timeout_ms = 0,
                .disable_auto_reconnect = true, // ai_cloud tự quản lý prewarm + 15s keep-alive, không chạy ngầm tự nối lại khi IDLE
                .keep_alive_enable = true,
                .keep_alive_idle = 10,
                .keep_alive_interval = 5,
                .keep_alive_count = 3,
            };
            ws_client = esp_websocket_client_init(&websocket_cfg);
            if (ws_client == NULL) {
                ESP_LOGE(TAG, "esp_websocket_client_init failed (returned NULL)");
                xSemaphoreGive(ws_mutex);
                return;
            }
            esp_websocket_register_events(ws_client, WEBSOCKET_EVENT_ANY, websocket_event_handler, (void *)ws_client);
            s_is_ws_connecting = true;
            esp_err_t err = esp_websocket_client_start(ws_client);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "esp_websocket_client_start failed: 0x%x", err);
                s_is_ws_connecting = false;
            }
        } else if (s_is_ws_connected && s_setup_complete) {
            gateway_device_state_t st;
            gateway_state_get(&st);
            uint8_t cur_reg_mask = (st.dimmer_registered ? 1 : 0) |
                                   (st.relay_registered ? 2 : 0) |
                                   (st.sensor_registered ? 4 : 0);
            if (s_setup_reg_mask != 0xFF && cur_reg_mask != s_setup_reg_mask) {
                ESP_LOGI(TAG, ">>> [KEEP-ALIVE INVALIDATED] Danh sách thiết bị đăng ký thay đổi (0x%x -> 0x%x) -> Làm mới Setup WebSocket... <<<",
                         s_setup_reg_mask, cur_reg_mask);
                s_is_ws_connected = false;
                s_setup_complete = false;
                s_ws_reprewarm_needed = true;
                if (s_tx_task_handle) {
                    xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CLEANUP, eSetBits);
                }
            } else {
                ESP_LOGI(TAG, ">>> [KEEP-ALIVE POOL HIT] WebSocket đã kết nối & Setup sẵn sàng (0ms độ trễ TLS)! <<<");
            }
        } else if (s_ws_task_active) {
            ESP_LOGD(TAG, "WebSocket task đang hoàn tất đóng/kết nối, chờ hoàn thành...");
        } else if (!s_is_ws_stopping) {
            ESP_LOGI(TAG, "Starting WebSocket in background...");
            s_is_ws_connecting = true;
            esp_err_t err = esp_websocket_client_start(ws_client);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "esp_websocket_client_start failed: 0x%x -> Scheduling WS cleanup", err);
                s_is_ws_connecting = false;
                xSemaphoreGive(ws_mutex);
                if (s_tx_task_handle) {
                    xTaskNotify(s_tx_task_handle, CLOUD_EVT_WS_CLEANUP, eSetBits);
                }
                return;
            }
        }
        xSemaphoreGive(ws_mutex);
    }
}

void ai_cloud_init(void) {
    ws_mutex = xSemaphoreCreateMutex();
    s_tx_rb_mutex = xSemaphoreCreateMutex();
    s_tool_resp_mutex = xSemaphoreCreateMutex();

    s_tx_pcm_buf = (uint8_t *)heap_caps_malloc(TX_PCM_BATCH_BYTES, MALLOC_CAP_SPIRAM);
    s_tx_base64_buf = (unsigned char *)heap_caps_malloc(TX_BASE64_BUF_SIZE, MALLOC_CAP_SPIRAM);
    s_tx_json_buf = (char *)heap_caps_malloc(TX_JSON_BUF_SIZE, MALLOC_CAP_SPIRAM);
    s_ws_rx_buf = (char *)heap_caps_malloc(WS_RX_BUF_SIZE + sizeof(rx_stamp_t), MALLOC_CAP_SPIRAM);
    s_rx_pcm_buf = (unsigned char *)heap_caps_malloc(RX_PCM_BUF_SIZE, MALLOC_CAP_SPIRAM);
    if (!s_tx_pcm_buf || !s_tx_base64_buf || !s_tx_json_buf || !s_ws_rx_buf || !s_rx_pcm_buf) {
        ESP_LOGE(TAG, "Failed to allocate static PSRAM buffers for TX/RX!");
    }

    // Khởi tạo TX Audio RingBuffer 256KB trong PSRAM (chứa được ~8 giây âm thanh PCM 16kHz không bao giờ tràn)
    s_tx_audio_ringbuf = xRingbufferCreateWithCaps(256 * 1024, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    if (!s_tx_audio_ringbuf) {
        ESP_LOGE(TAG, "Failed to create 256KB TX RingBuffer in PSRAM! Fallback to 128KB...");
        s_tx_audio_ringbuf = xRingbufferCreateWithCaps(128 * 1024, RINGBUF_TYPE_BYTEBUF, MALLOC_CAP_SPIRAM);
    }

    // Khởi tạo RX JSON RingBuffer (RINGBUF_TYPE_NOSPLIT) trong PSRAM: 768KB, fallback 512KB
    s_rx_json_ringbuf = xRingbufferCreateWithCaps(768 * 1024, RINGBUF_TYPE_NOSPLIT, MALLOC_CAP_SPIRAM);
    if (!s_rx_json_ringbuf) {
        ESP_LOGW(TAG, "Failed to create 768KB RX JSON RingBuffer in PSRAM! Fallback to 512KB...");
        s_rx_json_ringbuf = xRingbufferCreateWithCaps(512 * 1024, RINGBUF_TYPE_NOSPLIT, MALLOC_CAP_SPIRAM);
    }

    // Tạo luồng truyền âm thanh mạng độc lập & FSM Worker (Core 1, Priority 5, Stack 12KB trong PSRAM)
    xTaskCreatePinnedToCoreWithCaps(cloud_tx_task, "cloud_tx_task", 12288, NULL, 5, &s_tx_task_handle, 1, MALLOC_CAP_SPIRAM);
    // Tạo luồng Consumer parse JSON & decode Base64 PCM (Core 1, Priority 7, Stack 12KB trong PSRAM)
    xTaskCreatePinnedToCoreWithCaps(cloud_rx_process_task, "cloud_rx_task", 12288, NULL, 7, &s_rx_task_handle, 1, MALLOC_CAP_SPIRAM);

    s_session_timer = xTimerCreate("ai_session_tmr", pdMS_TO_TICKS(RESPONSE_TIMEOUT_MS), pdFALSE, (void *)0, session_timer_cb);
    s_keep_alive_timer = xTimerCreate("ai_ws_keep_alive", pdMS_TO_TICKS(WS_KEEP_ALIVE_TIMEOUT_MS), pdFALSE, (void *)0, ws_keep_alive_timer_cb);
    ESP_LOGI(TAG, "ai_cloud initialized (Clean FSM + Zero-Drop Audio Architecture + 15s Keep-Alive Ready).");
}

bool ai_cloud_start_turn(void) {
    // 1. Dừng ngay âm thanh cũ đang phát ra loa (Hỗ trợ Barge-In / ngắt lời)
    audio_hal_stop_playback();

    if (s_session_timer) {
        xTimerStop(s_session_timer, 0);
    }
    invalidate_rx();

    // 2. Lấy s_tx_rb_mutex, xả sạch mọi byte tồn dư trong s_tx_audio_ringbuf trước khi nhận pre-roll từ ai_edge
    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (s_tx_audio_ringbuf) {
            size_t dummy_sz;
            uint8_t *dummy_it;
            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
            }
        }
        xSemaphoreGive(s_tx_rb_mutex);
    }

    // 3. Đảm bảo kết nối đã được kích hoạt
    ai_cloud_prewarm_session();

    // 4. Chuyển sang trạng thái đệm BUFFERING (chờ Model 2 chốt lệnh đơn hay câu hỏi mở)
    __atomic_store_n(&s_interrupted, false, __ATOMIC_RELEASE);
    ++s_turn_generation;
    s_pcm_bytes_sent = 0;
    s_stt_seen = false;
    s_server_activity_started = false;
    s_current_state = AI_STATE_BUFFERING;
    reset_turn_flags(true);

    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_START_TURN, eSetBits);
    }

    return true;
}

void ai_cloud_commit_turn(void) {
    if (s_current_state == AI_STATE_BUFFERING) {
        ESP_LOGI(TAG, ">>> [BUFFERED-COMMIT] Commit turn: BUFFERING -> RECORDING. Starting live stream to Gemini Live! <<<");
        s_current_state = AI_STATE_RECORDING;
        if (s_tx_task_handle) {
            xTaskNotify(s_tx_task_handle, CLOUD_EVT_COMMIT_TURN, eSetBits);
        }
    }
}

void ai_cloud_send_audio_chunk(const uint8_t *data, size_t size) {
    if ((s_current_state != AI_STATE_RECORDING && s_current_state != AI_STATE_BUFFERING) || !data || size == 0 || s_turn_ending) {
        return;
    }

    if (!s_tx_audio_ringbuf) return;

    // Cắt dữ liệu lớn thành các chunk nhỏ 1920 bytes (~60ms) để không vượt quá khả năng đệm 1 frame
    const size_t max_chunk = 1920;
    size_t offset = 0;
    while (offset < size) {
        size_t to_send = size - offset;
        if (to_send > max_chunk) to_send = max_chunk;

        if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
            BaseType_t ok = xRingbufferSend(s_tx_audio_ringbuf, (void *)(data + offset), to_send, 0);
            xSemaphoreGive(s_tx_rb_mutex);
            if (ok != pdTRUE) {
                ESP_LOGW(TAG, "TX Audio Ringbuffer full! Dropped %u bytes (offset %u/%u)",
                         (unsigned int)to_send, (unsigned int)offset, (unsigned int)size);
                break;
            }
        } else {
            ESP_LOGW(TAG, "[LIVE_TX_DROP] queue busy, lost %u bytes", (unsigned)(size - offset));
            break;
        }
        offset += to_send;
    }
}

void ai_cloud_end_turn(void) {
    if (s_current_state != AI_STATE_BUFFERING && s_current_state != AI_STATE_RECORDING) {
        return;
    }
    ESP_LOGI(TAG, ">>> [CLIENT FALLBACK] Dứt câu nói. Đang xả toàn bộ audio còn lại trong RingBuffer để gửi audioStreamEnd... <<<");
    if (s_current_state == AI_STATE_BUFFERING) {
        s_current_state = AI_STATE_RECORDING;
    }
    s_turn_ending = true;
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_END_TURN, eSetBits);
    }
}

void ai_cloud_end_turn_buffered_auto(void) {
    if (s_current_state != AI_STATE_BUFFERING && s_current_state != AI_STATE_RECORDING) {
        return;
    }
    ESP_LOGI(TAG, ">>> [BUFFERED AUTO END] Xả phần audio đã đệm và kiểm tra Server VAD... <<<");
    if (s_current_state == AI_STATE_BUFFERING) {
        s_current_state = AI_STATE_RECORDING;
    }
    s_turn_ending = true;
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_END_TURN, eSetBits);
    }
}

void ai_cloud_end_turn_manual(void) {
    if (s_current_state != AI_STATE_BUFFERING && s_current_state != AI_STATE_RECORDING) {
        return;
    }
    ESP_LOGI(TAG, ">>> [MANUAL FINISH] Người dùng bấm gửi ngay -> Xả audio và chốt phản hồi... <<<");
    if (s_current_state == AI_STATE_BUFFERING) {
        s_current_state = AI_STATE_RECORDING;
    }
    s_turn_ending = true;
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_END_TURN, eSetBits);
    }
}

void ai_cloud_report_unmet_local_command(const char *cmd_label, bool is_registered) {
    if (!cmd_label) return;
    if (s_current_state != AI_STATE_BUFFERING && s_current_state != AI_STATE_RECORDING && s_current_state != AI_STATE_IDLE) {
        return;
    }

    const char *action_vi = "thực hiện lệnh này";
    const char *dev_vi = "Thiết bị";
    if (strcmp(cmd_label, "bat_den") == 0) {
        action_vi = "bật đèn";
        dev_vi = "Đèn chiếu sáng";
    } else if (strcmp(cmd_label, "tat_den") == 0) {
        action_vi = "tắt đèn";
        dev_vi = "Đèn chiếu sáng";
    } else if (strcmp(cmd_label, "bat_cong_tac") == 0) {
        action_vi = "bật công tắc";
        dev_vi = "Công tắc điện";
    } else if (strcmp(cmd_label, "tat_cong_tac") == 0) {
        action_vi = "tắt công tắc";
        dev_vi = "Công tắc điện";
    }

    if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (s_tx_audio_ringbuf) {
            size_t dummy_sz;
            uint8_t *dummy_it;
            while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
            }
        }
        xSemaphoreGive(s_tx_rb_mutex);
    }

    if (s_session_timer) {
        xTimerStop(s_session_timer, 0);
    }
    invalidate_rx();
    reset_turn_flags(true);
    s_mute_response_audio = false;
    expecting_first_chunk = true;

    if (!is_registered) {
        snprintf(s_direct_text_prompt, sizeof(s_direct_text_prompt),
                 "Người dùng vừa ra lệnh %s, nhưng %s hiện chưa được ghép nối vào mạng Thread của nhà. "
                 "Hãy trả lời ngắn gọn đúng 1 câu bằng tiếng Việt báo cho người dùng biết %s chưa được kết nối.",
                 action_vi, dev_vi, dev_vi);
    } else {
        snprintf(s_direct_text_prompt, sizeof(s_direct_text_prompt),
                 "Người dùng vừa ra lệnh %s, nhưng %s hiện đang ngoại tuyến mất kết nối. "
                 "Hãy trả lời ngắn gọn đúng 1 câu bằng tiếng Việt nhắc người dùng kiểm tra nguồn điện của %s.",
                 action_vi, dev_vi, dev_vi);
    }
    __atomic_store_n(&s_interrupted, false, __ATOMIC_RELEASE);
    s_pending_direct_text_turn = true;
    s_current_state = AI_STATE_RECORDING;

    ai_cloud_prewarm_session();
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_COMMIT_TURN, eSetBits);
    }
    ESP_LOGI(TAG, ">>> [UNMET LOCAL CMD -> DIRECT TEXT] '%s' (reg=%d) queued for Gemini Live <<<",
             cmd_label, is_registered ? 1 : 0);
}

void ai_cloud_stop_session(void) {
    if (s_abort_handling || s_abort_pending) {
        return;
    }
    bool was_incomplete = (s_current_state != AI_STATE_IDLE || s_turn_ending);

    if (was_incomplete) {
        // Chưa hoàn tất (bị ngắt giữa chừng do local match hoặc timeout) -> Yêu cầu Worker Task dọn dẹp & đóng WebSocket
        if (s_tx_task_handle) {
            xTaskNotify(s_tx_task_handle, CLOUD_EVT_CANCEL, eSetBits);
        }
    } else {
        // Lượt nói đã hoàn tất trọn vẹn: Khởi động timer Keep-Alive 15s an toàn
        if (s_is_ws_connected && s_setup_complete) {
            if (s_keep_alive_timer) {
                xTimerStop(s_keep_alive_timer, 0);
                xTimerStart(s_keep_alive_timer, 0);
                ESP_LOGI(TAG, ">>> [KEEP-ALIVE POOL] Giữ WebSocket kết nối sống trong 15s sẵn sàng cho lượt tiếp theo... <<<");
            }
        }
    }
}

void ai_cloud_cancel_turn(void) {
    ESP_LOGI(TAG, "Hủy lượt nói (khớp lệnh cục bộ hoặc no-speech)...");
    if (s_current_state == AI_STATE_BUFFERING) {
        if (s_tx_rb_mutex && xSemaphoreTake(s_tx_rb_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (s_tx_audio_ringbuf) {
                size_t dummy_sz;
                uint8_t *dummy_it;
                while ((dummy_it = (uint8_t *)xRingbufferReceive(s_tx_audio_ringbuf, &dummy_sz, 0)) != NULL) {
                    vRingbufferReturnItem(s_tx_audio_ringbuf, (void *)dummy_it);
                }
            }
            xSemaphoreGive(s_tx_rb_mutex);
        }
        s_current_state = AI_STATE_IDLE;
        reset_turn_flags(true);
        if (s_session_timer) xTimerStop(s_session_timer, 0);
        if (s_is_ws_connected && s_setup_complete && s_keep_alive_timer) {
            xTimerStop(s_keep_alive_timer, 0);
            xTimerStart(s_keep_alive_timer, 0);
            ESP_LOGI(TAG, ">>> [KEEP-ALIVE POOL] Cancel in BUFFERING: Giữ WebSocket kết nối sống trong 15s sẵn sàng... <<<");
        }
        return;
    }
    if (s_tx_task_handle) {
        xTaskNotify(s_tx_task_handle, CLOUD_EVT_CANCEL, eSetBits);
    }
}

bool ai_cloud_is_busy(void) {
    return (s_current_state != AI_STATE_IDLE);
}

bool ai_cloud_is_accepting_audio(void) {
    return (s_current_state == AI_STATE_BUFFERING || s_current_state == AI_STATE_RECORDING) &&
           !s_turn_ending && !s_server_activity_ended;
}

bool ai_cloud_is_ready(void) {
    return (s_is_ws_connected && s_setup_complete);
}


