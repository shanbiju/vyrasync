#include "diagnostics/board_diag.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "intelligence/music_state.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "vyra_diag";

void vyra_diag_collect_board_info(vyra_board_info_t *info) {
    memset(info, 0, sizeof(*info));
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    snprintf(info->chip_model, sizeof(info->chip_model), "%s",
             chip.model == CHIP_ESP32 ? "ESP32" : "ESP32-OTHER");
    info->revision = chip.revision;
    info->cores = chip.cores;
    uint32_t flash_sz = 0;
    if (esp_flash_get_size(NULL, &flash_sz) == ESP_OK) {
        info->flash_size_bytes = flash_sz;
    }
    info->psram_size_bytes = (uint32_t)esp_psram_get_size();
}

void vyra_diag_print_boot_banner(const vyra_board_info_t *info) {
    ESP_LOGI(TAG, "==========================================");
    ESP_LOGI(TAG, " VYRA Core v0.1 — Feel Every Frequency");
    ESP_LOGI(TAG, " Chip: %s rev %u (%u cores)", info->chip_model, info->revision, info->cores);
    ESP_LOGI(TAG, " Flash: %lu MB | PSRAM: %lu KB",
             (unsigned long)(info->flash_size_bytes / (1024U * 1024U)),
             (unsigned long)(info->psram_size_bytes / 1024U));
    ESP_LOGI(TAG, " Free Internal Heap: %lu bytes",
             (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ESP_LOGI(TAG, "==========================================");
}

int vyra_diag_format_telemetry_json(char *buf, size_t cap, const vyra_audio_features_t *feat,
                                    vyra_music_state_t state, uint8_t active_clusters, float fps) {
    uint32_t free_heap = esp_get_free_heap_size();
    return snprintf(
        buf, cap,
        "{\"type\":\"telemetry\",\"ts_ms\":%lu,\"sample_rate_hz\":%lu,"
        "\"left_rms\":%.3f,\"right_rms\":%.3f,\"balance\":%.3f,\"bpm\":%.1f,"
        "\"beat\":%s,\"onset\":%s,\"music_state\":\"%s\","
        "\"bands\":[%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f],"
        "\"active_clusters\":%u,\"fps\":%.1f,\"free_heap\":%lu}",
        (unsigned long)feat->timestamp_ms, (unsigned long)feat->sample_rate_hz,
        feat->stereo.left_rms, feat->stereo.right_rms, feat->stereo.balance, feat->bpm,
        feat->beat_detected ? "true" : "false", feat->onset_detected ? "true" : "false",
        vyra_music_state_name(state),
        feat->bands[0], feat->bands[1], feat->bands[2], feat->bands[3],
        feat->bands[4], feat->bands[5], feat->bands[6], feat->bands[7],
        feat->bands[8], feat->bands[9], feat->bands[10], feat->bands[11],
        feat->bands[12], feat->bands[13], feat->bands[14], feat->bands[15],
        active_clusters, fps, (unsigned long)free_heap);
}
