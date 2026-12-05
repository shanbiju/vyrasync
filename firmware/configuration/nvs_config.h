#ifndef VYRA_NVS_CONFIG_H
#define VYRA_NVS_CONFIG_H

#include "esp_err.h"
#include "vyra_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t schema_version;
    char device_name[32];
    bool power;
    uint8_t global_brightness;
    uint16_t max_current_ma;
    bool reduced_flashing;
    uint16_t sync_delay_bt_ms;
    uint16_t sync_delay_aux_ms;
    bool stereo_enabled;
    float stereo_separation;
    bool swap_lr;
    vyra_stereo_mapping_mode_t stereo_mode;
    vyra_operating_mode_t operating_mode;
    uint8_t palette_idx;
    uint8_t anim_pattern;
    uint8_t anim_speed;
    uint8_t intensity;
    bool anim_audio_react;
    uint8_t pattern_hold_sec;
    vyra_rgb_t static_color;
    vyra_output_config_t outputs[VYRA_MAX_OUTPUTS];
} vyra_config_t;

void vyra_config_defaults(vyra_config_t *cfg);
esp_err_t vyra_config_load(vyra_config_t *cfg);
esp_err_t vyra_config_save(const vyra_config_t *cfg);
esp_err_t vyra_config_reset(vyra_config_t *cfg);
esp_err_t vyra_config_save_preset(uint8_t slot, const vyra_config_t *cfg);
esp_err_t vyra_config_load_preset(uint8_t slot, vyra_config_t *cfg);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_NVS_CONFIG_H */
