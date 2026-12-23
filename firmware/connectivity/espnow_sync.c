#include "connectivity/espnow_sync.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include <string.h>

static const char *TAG = "vyra_espnow_tx";
static const uint8_t s_bcast_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static bool s_ready = false;

esp_err_t vyra_espnow_tx_init(void) {
    esp_err_t err = esp_now_init();
    if (err != ESP_OK && err != ESP_ERR_ESPNOW_EXIST) {
        ESP_LOGE(TAG, "esp_now_init failed: %s", esp_err_to_name(err));
        return err;
    }
    esp_now_peer_info_t peer = {0};
    memcpy(peer.peer_addr, s_bcast_mac, 6);
    peer.channel = 0; /* Current Wi-Fi AP channel */
    peer.ifidx = WIFI_IF_AP;
    peer.encrypt = false;
    if (!esp_now_is_peer_exist(s_bcast_mac)) {
        err = esp_now_add_peer(&peer);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_now_add_peer failed: %s", esp_err_to_name(err));
            return err;
        }
    }
    s_ready = true;
    ESP_LOGI(TAG, "ESP-NOW Beat Sync TX ready (broadcast paired)");
    return ESP_OK;
}

void vyra_espnow_tx_send(const vyra_espnow_sync_t *pkt) {
    if (!s_ready || !pkt) return;
    esp_now_send(s_bcast_mac, (const uint8_t *)pkt, sizeof(*pkt));
}
