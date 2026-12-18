#ifndef VYRA_CLUSTER_ENGINE_H
#define VYRA_CLUSTER_ENGINE_H

#include "vyra_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    vyra_cluster_t pool[VYRA_CLUSTER_POOL_SIZE];
    vyra_operating_mode_t mode;
    vyra_stereo_mapping_mode_t stereo_mode;
    bool stereo_enabled;
    float stereo_separation;
    bool swap_lr;
    bool reduced_flashing;
    float intensity;
    bool auto_palette;
    uint8_t palette_idx;
    float color_cursor;
    float ambient_phase;
    float spawn_cooldown_ms;
    vyra_rgb_t static_color;
    uint8_t anim_pattern;
    uint8_t anim_speed;
    bool anim_audio_react;
    float latest_energy;
    float latest_bass;
    float beat_flash;
    bool auto_wled_active;
    uint8_t auto_wled_pat;
    uint8_t pattern_hold_sec;
    uint8_t prev_anim_pat;
    uint8_t auto_pat_idx;
    float pat_elapsed_s;
    float pat_blend;
    float beat_phase;
    float locked_bpm;
    uint32_t last_real_beat_ms;
    vyra_music_state_t prev_music_state;
    uint8_t state_beat_count;
    uint8_t beat_style;
    uint8_t hit_pin;
    uint8_t hit_mode;
    float hit_env;
    uint16_t px_cursor[2];
    uint32_t beat_step;
    float peak_env;
    float auto_inten;
    float prev_sub_bass;
} vyra_choreo_t;

void vyra_choreo_init(vyra_choreo_t *ch);
uint8_t vyra_choreo_active_count(const vyra_choreo_t *ch);
void vyra_choreo_step(vyra_choreo_t *ch, float dt_ms, const vyra_audio_features_t *feat,
                      vyra_music_state_t state, const vyra_output_config_t *outputs,
                      uint8_t num_outputs);
void vyra_choreo_render_output(const vyra_choreo_t *ch, const vyra_output_config_t *out,
                               vyra_rgb_t *pixel_buf);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_CLUSTER_ENGINE_H */
