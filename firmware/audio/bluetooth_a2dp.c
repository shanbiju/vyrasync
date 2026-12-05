#include "audio/bluetooth_a2dp.h"

#include "esp_a2dp_api.h"
#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "vyra_a2dp";
static vyra_pcm_ring_t *s_ring = NULL;
static volatile bool s_bt_connected = false;
static volatile bool s_bt_streaming = false;
static volatile uint32_t s_sample_rate = 44100;

static void bt_a2d_data_cb(const uint8_t *data, uint32_t len) {
    if (!s_ring || !data || len < 4) {
        return;
    }
    /* A2DP SBC decoded payload is 16-bit signed interleaved L/R PCM */
    size_t frames = len / (2U * sizeof(int16_t));
    vyra_pcm_ring_push(s_ring, (const int16_t *)data, frames);
}

static void bt_a2d_cb(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *param) {
    switch (event) {
        case ESP_A2D_CONNECTION_STATE_EVT:
            s_bt_connected = (param->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED);
            if (!s_bt_connected) {
                s_bt_streaming = false;
            }
            ESP_LOGI(TAG, "A2DP connection state: %d", param->conn_stat.state);
            break;
        case ESP_A2D_AUDIO_STATE_EVT:
            s_bt_streaming = (param->audio_stat.state == ESP_A2D_AUDIO_STATE_STARTED);
            ESP_LOGI(TAG, "A2DP audio state: %d", param->audio_stat.state);
            break;
        case ESP_A2D_AUDIO_CFG_EVT:
            if (param->audio_cfg.mcc.type == ESP_A2D_MCT_SBC) {
                uint8_t oct0 = param->audio_cfg.mcc.cie.sbc[0];
                if (oct0 & 0x20) s_sample_rate = 44100;
                else if (oct0 & 0x10) s_sample_rate = 48000;
                else if (oct0 & 0x40) s_sample_rate = 32000;
                else if (oct0 & 0x80) s_sample_rate = 16000;
                if (s_ring) {
                    s_ring->sample_rate_hz = s_sample_rate;
                }
                ESP_LOGI(TAG, "A2DP SBC sample rate: %lu Hz", (unsigned long)s_sample_rate);
            }
            break;
        default:
            break;
    }
}

static void bt_gap_cb(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param) {
    if (event == ESP_BT_GAP_AUTH_CMPL_EVT) {
        ESP_LOGI(TAG, "BT auth complete: %s", param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS ? "OK" : "FAIL");
    }
}

esp_err_t vyra_bt_a2dp_init(const char *device_name, vyra_pcm_ring_t *ring) {
    s_ring = ring;
    esp_err_t ret = esp_bt_controller_mem_release(ESP_BT_MODE_BLE);
    (void)ret; /* Keep BTDM compatible if BLE enabled later; ignore if not released */

    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    esp_bt_gap_register_callback(bt_gap_cb);
    esp_bt_gap_set_device_name(device_name ? device_name : "VYRA Core");

    esp_a2d_register_callback(bt_a2d_cb);
    esp_a2d_sink_register_data_callback(bt_a2d_data_cb);
    esp_a2d_sink_init();

    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_GENERAL_DISCOVERABLE);
    ESP_LOGI(TAG, "BT A2DP Sink started as \"%s\"", device_name ? device_name : "VYRA Core");
    return ESP_OK;
}

bool vyra_bt_is_connected(void) { return s_bt_connected; }
bool vyra_bt_is_streaming(void) { return s_bt_streaming; }
uint32_t vyra_bt_get_sample_rate(void) { return s_sample_rate; }
