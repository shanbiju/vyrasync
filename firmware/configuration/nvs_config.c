#include "configuration/nvs_config.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

static const char *TAG = "vyra_nvs";
static const char *NVS_NS = "vyra_cfg";
static const char *NVS_KEY = "config_v3";

void vyra_config_defaults(vyra_config_t *cfg) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->schema_version = 1U;
    strncpy(cfg->device_name, "VYRA Core", sizeof(cfg->device_name) - 1);
    cfg->power = true;
    cfg->global_brightness = 160;
    cfg->max_current_ma = 2500;
    cfg->reduced_flashing = false;
    cfg->sync_delay_bt_ms = 0;
    cfg->sync_delay_aux_ms = 0;
    cfg->stereo_enabled = true;
    cfg->stereo_separation = 0.85f;
    cfg->swap_lr = false;
    cfg->stereo_mode = VYRA_STEREO_AUTO_CHOREOGRAPHY;
    cfg->operating_mode = VYRA_MODE_AUTOMATIC;
    cfg->palette_idx = 0;
    cfg->anim_pattern = 255;
    cfg->anim_speed = 50;
    cfg->intensity = 200;
    cfg->anim_audio_react = true;
    cfg->pattern_hold_sec = 10;
    cfg->static_color = (vyra_rgb_t){168, 85, 247};

    static const uint8_t def_gpios[VYRA_MAX_OUTPUTS] = {5, 19, 18, 21, 22, 23};
    for (int i = 0; i < VYRA_MAX_OUTPUTS; ++i) {
        cfg->outputs[i] = (vyra_output_config_t){
            .output_id = (uint8_t)i,
            .enabled = true,
            .gpio = def_gpios[i],
            .pixel_count = 30,
            .pixels_per_meter = 60,
            .color_order = VYRA_COLOR_GRB,
            .reversed = false,
            .brightness = 255,
            .max_current_ma = 1500,
            .freq_zone = (i == 1) ? VYRA_FREQ_BASS : VYRA_FREQ_ALL,
            .solid_override = false,
            .solid_color = (i == 0) ? (vyra_rgb_t){168, 85, 247} : (vyra_rgb_t){0, 212, 255},
            .is_star = (i >= 1),
            .star_arms = {6, 6, 6, 6, 6}
        };
    }
}

static void validate_config(vyra_config_t *cfg) {
    if (cfg->schema_version != 1U) {
        vyra_config_defaults(cfg);
        return;
    }
    if (cfg->device_name[0] == '\0') {
        strncpy(cfg->device_name, "VYRA Core", sizeof(cfg->device_name) - 1);
    }
    if (cfg->max_current_ma < 250) cfg->max_current_ma = 250;
    if (cfg->sync_delay_bt_ms > 500) cfg->sync_delay_bt_ms = 500;
    if (cfg->anim_pattern > 22 && cfg->anim_pattern != 255) cfg->anim_pattern = 255;
    if (cfg->anim_speed < 5 || cfg->anim_speed > 200) cfg->anim_speed = 50;
    if (cfg->intensity < 10) cfg->intensity = 200;
    if (cfg->pattern_hold_sec < 3 || cfg->pattern_hold_sec > 60) cfg->pattern_hold_sec = 10;
    for (int i = 0; i < VYRA_MAX_OUTPUTS; ++i) {
        if (cfg->outputs[i].pixel_count < 1 || cfg->outputs[i].pixel_count > VYRA_MAX_PIXELS_PER_OUT) {
            cfg->outputs[i].pixel_count = 30;
        }
        static const uint8_t def_gpios[VYRA_MAX_OUTPUTS] = {5, 19, 18, 21, 22, 23};
        if (cfg->outputs[i].gpio == 16 || cfg->outputs[i].gpio == 17 || cfg->outputs[i].gpio == 0) {
            cfg->outputs[i].gpio = def_gpios[i];
        }
        for (int a = 0; a < 5; ++a) {
            if (cfg->outputs[i].star_arms[a] < 1 || cfg->outputs[i].star_arms[a] > 180) {
                cfg->outputs[i].star_arms[a] = 6;
            }
        }
    }
}

esp_err_t vyra_config_load(vyra_config_t *cfg) {
    vyra_config_defaults(cfg);
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "No saved NVS config (%s); using defaults", esp_err_to_name(err));
        return vyra_config_save(cfg);
    }
    size_t sz = sizeof(*cfg);
    err = nvs_get_blob(h, NVS_KEY, cfg, &sz);
    nvs_close(h);
    if (err != ESP_OK || sz != sizeof(*cfg)) {
        ESP_LOGW(TAG, "Invalid NVS config size/read; resetting defaults");
        vyra_config_defaults(cfg);
        return vyra_config_save(cfg);
    }
    validate_config(cfg);
    return ESP_OK;
}

esp_err_t vyra_config_save(const vyra_config_t *cfg) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, NVS_KEY, cfg, sizeof(*cfg));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Saved config to NVS (%s)", esp_err_to_name(err));
    return err;
}

esp_err_t vyra_config_reset(vyra_config_t *cfg) {
    vyra_config_defaults(cfg);
    return vyra_config_save(cfg);
}

esp_err_t vyra_config_save_preset(uint8_t slot, const vyra_config_t *cfg) {
    if (slot > 3 || !cfg) return ESP_ERR_INVALID_ARG;
    char key[16];
    snprintf(key, sizeof(key), "preset_%u", (unsigned)slot);
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, key, cfg, sizeof(*cfg));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

esp_err_t vyra_config_load_preset(uint8_t slot, vyra_config_t *cfg) {
    if (slot > 3 || !cfg) return ESP_ERR_INVALID_ARG;
    char key[16];
    snprintf(key, sizeof(key), "preset_%u", (unsigned)slot);
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READONLY, &h);
    if (err != ESP_OK) return err;
    size_t sz = sizeof(*cfg);
    vyra_config_t tmp;
    err = nvs_get_blob(h, key, &tmp, &sz);
    nvs_close(h);
    if (err != ESP_OK || sz != sizeof(*cfg)) return ESP_ERR_NOT_FOUND;
    validate_config(&tmp);
    *cfg = tmp;
    return vyra_config_save(cfg);
}
