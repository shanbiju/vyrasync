#include "choreography/cluster_engine.h"
#include <math.h>
#include <string.h>

#define VYRA_NUM_PALETTES 30U

static const vyra_rgb_t s_palettes[VYRA_NUM_PALETTES][4] = {
    {{168, 85, 247}, {34, 211, 238}, {245, 245, 250}, {124, 58, 237}}, /* 0: purple_cyan */
    {{255, 0, 128},  {0, 245, 255},  {168, 85, 247},  {255, 215, 0}},  /* 1: cyberpunk */
    {{34, 211, 238}, {59, 130, 246}, {139, 92, 246},  {236, 72, 153}}, /* 2: electronic */
    {{57, 255, 20},  {0, 255, 255},  {255, 20, 147},  {255, 255, 0}},  /* 3: neon */
    {{255, 190, 90}, {245, 245, 250}, {168, 85, 247}, {56, 189, 248}}, /* 4: concert */
    {{14, 165, 233}, {34, 211, 238}, {20, 184, 166},  {99, 102, 241}}, /* 5: ocean */
    {{251, 146, 60}, {244, 63, 94},  {168, 85, 247},  {253, 224, 71}}, /* 6: sunset */
    {{255, 147, 41}, {255, 197, 143},{239, 68, 68},   {250, 204, 21}}, /* 7: warm */
    {{245, 245, 250},{148, 163, 184},{34, 211, 238},  {168, 85, 247}}, /* 8: minimal */
    {{34, 197, 94},  {168, 85, 247}, {16, 185, 129},  {192, 132, 252}},/* 9: green_purple */
    /* Curated High-Contrast Duotone & Concert Palettes */
    {{0, 255, 102},  {0, 220, 90},   {255, 228, 238}, {255, 245, 248}},/* 10: duo_emerald_blush */
    {{124, 58, 237}, {147, 51, 234}, {255, 158, 44},  {255, 204, 102}},/* 11: duo_violet_amber */
    {{235, 248, 255},{34, 211, 238}, {236, 72, 153},  {255, 255, 255}},/* 12: duo_ice_magenta */
    {{14, 165, 233}, {37, 99, 235},  {217, 70, 239},  {192, 38, 211}}, /* 13: duo_cobalt_magenta */
    {{239, 35, 60},  {220, 20, 60},  {240, 248, 255}, {255, 255, 255}},/* 14: duo_crimson_ice */
    {{16, 185, 129}, {52, 211, 153}, {255, 90, 95},   {255, 130, 110}},/* 15: duo_mint_coral */
    {{250, 204, 21}, {245, 158, 11}, {67, 56, 202},   {99, 102, 241}}, /* 16: duo_gold_indigo */
    {{0, 230, 255},  {56, 189, 248}, {255, 180, 90},  {255, 215, 150}},/* 17: duo_cyan_tungsten */
    {{163, 230, 53}, {132, 204, 22}, {168, 85, 247},  {126, 34, 206}}, /* 18: duo_lime_purple */
    {{220, 38, 38},  {239, 68, 68},  {6, 182, 212},   {34, 211, 238}}, /* 19: duo_red_cyan */
    {{253, 186, 116},{251, 146, 60}, {37, 99, 235},   {29, 78, 216}},  /* 20: duo_peach_royal */
    {{109, 40, 217}, {139, 92, 246}, {248, 250, 252}, {226, 232, 240}},/* 21: duo_uv_ice */
    {{34, 197, 94},  {16, 185, 129}, {244, 63, 94},   {236, 72, 153}}, /* 22: duo_toxic_pink */
    {{249, 115, 22}, {234, 88, 12},  {20, 184, 166},  {13, 148, 136}}, /* 23: duo_tangerine_teal */
    {{251, 113, 133},{244, 114, 182},{30, 58, 138},   {59, 130, 246}}, /* 24: duo_rosegold_navy */
    {{250, 204, 21}, {234, 179, 8},  {217, 70, 239},  {192, 38, 211}}, /* 25: duo_yellow_magenta */
    {{45, 212, 191}, {34, 211, 238}, {239, 68, 68},   {249, 115, 22}}, /* 26: duo_aqua_orange */
    {{255, 255, 255},{226, 232, 240},{29, 78, 216},   {37, 99, 235}},  /* 27: duo_white_cobalt */
    {{255, 30, 30},  {34, 255, 80},  {30, 100, 255},  {255, 255, 255}},/* 28: tri_rave_rgb */
    {{236, 72, 153}, {139, 92, 246}, {34, 211, 238},  {244, 63, 94}}   /* 29: tri_synthwave */
};

static vyra_rgb_t hsv_rgb(float h, float s, float v) {
    h = fmodf(h, 1.0f);
    if (h < 0.0f) h += 1.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h * 6.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    int hi = (int)(h * 6.0f);
    if (hi == 0) { r = c; g = x; }
    else if (hi == 1) { r = x; g = c; }
    else if (hi == 2) { g = c; b = x; }
    else if (hi == 3) { g = x; b = c; }
    else if (hi == 4) { r = x; b = c; }
    else { r = c; b = x; }
    return (vyra_rgb_t){(uint8_t)((r + m) * 255.0f), (uint8_t)((g + m) * 255.0f), (uint8_t)((b + m) * 255.0f)};
}

static vyra_rgb_t sample_palette(uint8_t pal_idx, float norm) {
    uint8_t idx = pal_idx % VYRA_NUM_PALETTES;
    float p = fmodf(fabsf(norm), 1.0f) * 4.0f;
    int i0 = ((int)p) & 3;
    int i1 = (i0 + 1) & 3;
    float f = p - (float)((int)p);
    vyra_rgb_t c0 = s_palettes[idx][i0];
    vyra_rgb_t c1 = s_palettes[idx][i1];
    vyra_rgb_t out = {
        (uint8_t)(c0.r + (c1.r - c0.r) * f),
        (uint8_t)(c0.g + (c1.g - c0.g) * f),
        (uint8_t)(c0.b + (c1.b - c0.b) * f)
    };
    return out;
}

static vyra_cluster_t *alloc_cluster(vyra_choreo_t *ch) {
    for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
        if (!ch->pool[i].active) {
            return &ch->pool[i];
        }
    }
    int oldest = 0;
    float best_score = -1.0f;
    for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
        float sc = ch->pool[i].age_ms / fmaxf(ch->pool[i].lifetime_ms, 1.0f);
        if (sc > best_score) {
            best_score = sc;
            oldest = i;
        }
    }
    return &ch->pool[oldest];
}

static void spawn_cluster(vyra_choreo_t *ch, uint8_t out_id, float pos, float width,
                          vyra_rgb_t col, float bright, float vel, float life_ms,
                          vyra_movement_pattern_t pat, float stereo_aff) {
    vyra_cluster_t *c = alloc_cluster(ch);
    c->active = true;
    c->output_id = out_id;
    c->position = fminf(1.0f, fmaxf(0.0f, pos));
    c->width = fminf(0.85f, fmaxf(0.03f, width));
    c->color = col;
    c->brightness = fminf(1.0f, fmaxf(0.0f, bright));
    c->velocity = vel;
    c->direction = (vel >= 0.0f) ? 1 : -1;
    c->age_ms = 0.0f;
    c->lifetime_ms = fmaxf(80.0f, life_ms);
    c->attack_ms = ch->reduced_flashing ? 55.0f : 0.0f;
    c->release_ms = ch->reduced_flashing ? 140.0f : 85.0f;
    c->stereo_affinity = stereo_aff;
    c->pattern = pat;
    c->blend_mode = VYRA_BLEND_ADD;
}

void vyra_choreo_init(vyra_choreo_t *ch) {
    memset(ch, 0, sizeof(*ch));
    for (uint16_t i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
        ch->pool[i].cluster_id = i;
    }
    ch->mode = VYRA_MODE_AUTOMATIC;
    ch->stereo_mode = VYRA_STEREO_AUTO_CHOREOGRAPHY;
    ch->stereo_enabled = true;
    ch->stereo_separation = 0.85f;
    ch->intensity = 0.85f;
    ch->auto_palette = true;
    ch->palette_idx = 10;
    ch->static_color = (vyra_rgb_t){168, 85, 247};
    ch->anim_pattern = 255;
    ch->anim_speed = 50;
    ch->anim_audio_react = true;
    ch->pattern_hold_sec = 10;
    ch->pat_blend = 1.0f;
    ch->auto_wled_active = true;
    ch->auto_wled_pat = 23;
    ch->locked_bpm = 124.0f;
    ch->peak_env = 0.35f;
    ch->auto_inten = 1.0f;
}

uint8_t vyra_choreo_active_count(const vyra_choreo_t *ch) {
    uint8_t n = 0;
    for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
        if (ch->pool[i].active) n++;
    }
    return n;
}

void vyra_choreo_step(vyra_choreo_t *ch, float dt_ms, const vyra_audio_features_t *feat,
                      vyra_music_state_t state, const vyra_output_config_t *outputs,
                      uint8_t num_outputs) {
    float bpm_mul = (ch->locked_bpm >= 60.0f && ch->locked_bpm <= 190.0f) ? (ch->locked_bpm / 120.0f) : 1.0f;
    float spd = (ch->mode == VYRA_MODE_ANIMATED)
                ? (0.25f + ((float)ch->anim_speed / 100.0f) * 1.5f)
                : (bpm_mul * (0.55f + ch->latest_energy * 1.45f + ch->beat_flash * 0.65f));
    ch->ambient_phase = fmodf(ch->ambient_phase + dt_ms * 0.00075f * spd, 1000.0f);
    if (ch->pat_blend < 1.0f) {
        ch->pat_blend = fminf(1.0f, ch->pat_blend + dt_ms * 0.00125f);
    }
    if (ch->spawn_cooldown_ms > 0.0f) {
        ch->spawn_cooldown_ms = fmaxf(0.0f, ch->spawn_cooldown_ms - dt_ms);
    }

    float dt_s = dt_ms * 0.001f;
    for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
        vyra_cluster_t *c = &ch->pool[i];
        if (!c->active) continue;
        c->age_ms += dt_ms;
        if (c->age_ms >= c->lifetime_ms) {
            c->active = false;
            continue;
        }
        if (c->pattern == VYRA_PATTERN_LINEAR) {
            c->position += c->velocity * dt_s;
        } else if (c->pattern == VYRA_PATTERN_PING_PONG) {
            c->position += c->velocity * dt_s;
            if (c->position <= 0.05f || c->position >= 0.95f) {
                c->velocity = -c->velocity;
                c->position = fminf(0.95f, fmaxf(0.05f, c->position));
            }
        } else if (c->pattern == VYRA_PATTERN_EXPAND) {
            c->width = fminf(0.75f, c->width + 0.35f * dt_s);
        } else if (c->pattern == VYRA_PATTERN_PAN_FOLLOW && ch->stereo_enabled) {
            float bal = ch->swap_lr ? -feat->stereo.balance : feat->stereo.balance;
            float target = 0.5f + 0.42f * bal * ch->stereo_separation;
            c->position += (target - c->position) * fminf(1.0f, dt_s * 10.0f);
        }
    }

    if (ch->mode == VYRA_MODE_SLEEP) {
        for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) ch->pool[i].active = false;
        return;
    }
    if (ch->mode == VYRA_MODE_ANIMATED || ch->mode == VYRA_MODE_AUTOMATIC) {
        float e = feat->stereo.is_silent ? 0.0f : feat->combined_energy;
        float b = feat->stereo.is_silent ? 0.0f : fmaxf(feat->sub_bass, feat->bass);
        ch->latest_energy += (e - ch->latest_energy) * 0.85f;
        ch->latest_bass += (b - ch->latest_bass) * 0.90f;
        if (feat->stereo.is_silent) {
            ch->peak_env *= 0.995f;
            ch->auto_inten = 0.0f;
        } else {
            ch->peak_env = fmaxf(0.18f, fmaxf(e, ch->peak_env * 0.996f));
            float norm_e = e / ch->peak_env;
            ch->auto_inten = fminf(1.45f, fmaxf(0.55f, norm_e));
        }
        if (feat->beat_detected && !feat->stereo.is_silent) {
            ch->beat_flash = 1.0f;
            ch->hit_env = 1.0f;
        } else {
            ch->beat_flash = fmaxf(0.0f, ch->beat_flash - dt_ms * 0.005f);
            float floor_e = feat->stereo.is_silent ? 0.0f : fminf(0.45f, ch->latest_energy * 0.55f);
            ch->hit_env = fmaxf(floor_e, ch->hit_env - dt_ms * 0.0032f);
        }
        if (ch->mode == VYRA_MODE_ANIMATED) {
            if (ch->anim_pattern == 255) {
                float hold = (ch->pattern_hold_sec >= 3) ? (float)ch->pattern_hold_sec : 10.0f;
                ch->pat_elapsed_s += dt_s;
                if (ch->pat_elapsed_s >= hold) {
                    ch->pat_elapsed_s = 0.0f;
                    ch->prev_anim_pat = ch->auto_pat_idx;
                    ch->auto_pat_idx = (uint8_t)((ch->auto_pat_idx + 1U) % 70U);
                    ch->pat_blend = 0.0f;
                }
            }
            return;
        }
    }
    if (ch->mode == VYRA_MODE_AMBIENT) {
        if (vyra_choreo_active_count(ch) < 3) {
            for (uint8_t o = 0; o < num_outputs; ++o) {
                if (!outputs[o].enabled || outputs[o].solid_override) continue;
                spawn_cluster(ch, outputs[o].output_id, 0.2f + 0.6f * ch->ambient_phase, 0.22f,
                              sample_palette(ch->palette_idx, ch->ambient_phase), 0.55f,
                              (o % 2 == 0) ? 0.06f : -0.06f, 2400.0f, VYRA_PATTERN_PING_PONG, 0.0f);
            }
        }
        return;
    }
    if (ch->mode == VYRA_MODE_STATIC) {
        return;
    }
    if (state == VYRA_STATE_SILENCE || feat->stereo.is_silent ||
        (state == VYRA_STATE_BREAKDOWN && feat->combined_energy < 0.11f)) {
        ch->latest_energy = 0.0f;
        ch->latest_bass = 0.0f;
        ch->beat_flash = 0.0f;
        ch->hit_env = 0.0f;
        for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
            if (ch->pool[i].active) {
                ch->pool[i].lifetime_ms = fminf(ch->pool[i].lifetime_ms, ch->pool[i].age_ms + 30.0f);
            }
        }
        return;
    }

    /* Predictive Beat-Phase PLL: tracks BPM and anticipates the next downbeat */
    if (feat->bpm >= 65.0f && feat->bpm <= 190.0f) {
        ch->locked_bpm = (ch->locked_bpm < 1.0f) ? feat->bpm : (0.85f * ch->locked_bpm + 0.15f * feat->bpm);
    } else if (ch->locked_bpm < 1.0f) {
        ch->locked_bpm = 124.0f;
    }
    ch->beat_phase += (ch->locked_bpm / 60.0f) * dt_s;
    bool pred_beat = false;
    if (feat->beat_detected) {
        ch->beat_phase = 0.0f;
        ch->last_real_beat_ms = feat->timestamp_ms;
    } else if (ch->beat_phase >= 1.0f) {
        ch->beat_phase = fmodf(ch->beat_phase, 1.0f);
        /* Fire predictive beat only while music is actively playing (within 1.5s of real beat) */
        if (feat->combined_energy > 0.12f && (feat->timestamp_ms - ch->last_real_beat_ms) < 1500U) {
            pred_beat = true;
            ch->beat_flash = 0.85f;
        }
    }

    bool trig = feat->beat_detected || pred_beat || feat->onset_detected || feat->stereo.left_onset || feat->stereo.right_onset;
    if (!trig && !( (state == VYRA_STATE_HIGH_ENERGY || state == VYRA_STATE_DROP) &&
                    feat->combined_energy > 0.15f && vyra_choreo_active_count(ch) == 0 )) {
        return;
    }
    if (ch->spawn_cooldown_ms > 0.0f && !feat->beat_detected && !pred_beat) return;

    if (ch->auto_palette) {
        if (state == VYRA_STATE_CALM) ch->palette_idx = 17;
        else if (state == VYRA_STATE_BASS_DOMINANT) ch->palette_idx = 10;
        else if (state == VYRA_STATE_BUILDUP) ch->palette_idx = 11;
        else if (state == VYRA_STATE_PERCUSSION_DOMINANT) ch->palette_idx = 12;
        else if (state == VYRA_STATE_HIGH_ENERGY || state == VYRA_STATE_DROP) ch->palette_idx = 13;
        else if (state == VYRA_STATE_MELODY_DOMINANT) ch->palette_idx = 11;
        else ch->palette_idx = 10;
    }

    ch->spawn_cooldown_ms = ch->reduced_flashing ? 95.0f : 42.0f;
    ch->color_cursor = fmodf(ch->color_cursor + ((feat->beat_detected || pred_beat) ? 0.50f : 0.16f), 1.0f);
    vyra_rgb_t c_pri = sample_palette(ch->palette_idx, ch->color_cursor);
    vyra_rgb_t c_sec = sample_palette(ch->palette_idx, ch->color_cursor + 0.50f);

    float bal = ch->swap_lr ? -feat->stereo.balance : feat->stereo.balance;
    float le = ch->swap_lr ? feat->stereo.right_rms : feat->stereo.left_rms;
    float re = ch->swap_lr ? feat->stereo.left_rms : feat->stereo.right_rms;

    vyra_stereo_mapping_mode_t sm = ch->stereo_enabled ? ch->stereo_mode : VYRA_STEREO_COMBINED_MONO;
    if (sm == VYRA_STEREO_DUAL_OUTPUT_SPLIT && num_outputs >= 2) {
        if (le > 0.03f) {
            spawn_cluster(ch, 0, 0.25f + 0.5f * fmodf(ch->color_cursor, 1.0f), 0.22f + 0.35f * le, c_pri,
                          fminf(1.0f, 0.4f + le * ch->intensity), 0.45f, 280.0f, VYRA_PATTERN_PING_PONG, -1.0f);
        }
        if (re > 0.03f) {
            spawn_cluster(ch, 1, 0.75f - 0.5f * fmodf(ch->color_cursor, 1.0f), 0.22f + 0.35f * re, c_sec,
                          fminf(1.0f, 0.4f + re * ch->intensity), -0.45f, 280.0f, VYRA_PATTERN_PING_PONG, 1.0f);
        }
        return;
    }

    static uint32_t s_step_idx = 0;
    s_step_idx++;
    uint8_t phase = (uint8_t)((s_step_idx / 4U) % 4U);
    if (ch->mode == VYRA_MODE_AUTOMATIC && !(ch->stereo_enabled && ch->stereo_mode == VYRA_STEREO_DUAL_OUTPUT_SPLIT)) {
        ch->pat_elapsed_s += dt_s;
        bool sudden_drop = ((state == VYRA_STATE_DROP && ch->prev_music_state != VYRA_STATE_DROP) ||
                            (feat->sub_bass > 0.42f && feat->sub_bass > ch->prev_sub_bass * 1.40f && ch->pat_elapsed_s >= 0.55f));
        ch->prev_sub_bass = 0.70f * ch->prev_sub_bass + 0.30f * feat->sub_bass;

        if (sudden_drop) {
            ch->prev_music_state = state;
            ch->state_beat_count = 0;
            ch->beat_style = (uint8_t)((ch->beat_style + 1U) % 100U);
            if (ch->auto_palette) {
                static const uint8_t k_drop_pals[20] = {10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29};
                static uint8_t s_dp = 0;
                s_dp = (uint8_t)((s_dp + 1U) % 20U);
                ch->palette_idx = k_drop_pals[s_dp];
            }
            ch->pat_elapsed_s = 0.0f;
        } else if (state != ch->prev_music_state) {
            ch->prev_music_state = state;
            if (ch->pat_elapsed_s >= 2.0f && state != VYRA_STATE_SILENCE && state != VYRA_STATE_BREAKDOWN) {
                ch->state_beat_count = 0;
                ch->beat_style = (uint8_t)((ch->beat_style + 1U) % 100U);
                ch->pat_elapsed_s = 0.0f;
            }
        } else if (feat->beat_detected || pred_beat) {
            ch->state_beat_count++;
            if (ch->state_beat_count >= 8U && ch->pat_elapsed_s >= 2.2f) {
                ch->state_beat_count = 0;
                ch->beat_style = (uint8_t)((ch->beat_style + 1U) % 100U);
                ch->pat_elapsed_s = 0.0f;
            }
        }

        if (feat->beat_detected || pred_beat || feat->onset_detected) {
            ch->hit_env = 1.0f;
            ch->beat_step++;
            float sbal = ch->swap_lr ? -feat->stereo.balance : feat->stereo.balance;
            int step_dir = (sbal < -0.15f) ? 1 : ((sbal > 0.15f) ? -1 : (((ch->beat_step % 16U) < 8U) ? 1 : -1));
            uint16_t n0 = (num_outputs > 0 && outputs[0].pixel_count > 0) ? outputs[0].pixel_count : 30U;
            uint16_t n1 = (num_outputs > 1 && outputs[1].pixel_count > 0) ? outputs[1].pixel_count : 30U;
            int step0 = (n0 >= 12U) ? (int)(n0 / 12U) : 1;
            int step1 = (n1 >= 10U) ? (int)(n1 / 10U) : 1;
            ch->px_cursor[0] = (uint16_t)(((int)ch->px_cursor[0] + step_dir * step0 + (int)n0) % (int)n0);
            ch->px_cursor[1] = (uint16_t)(((int)ch->px_cursor[1] + step_dir * step1 + (int)n1) % (int)n1);

            bool bass_hit = (feat->sub_bass > 0.30f || feat->bass > 0.35f);
            uint8_t geo = (uint8_t)(ch->beat_style % 20U);
            uint8_t route = (uint8_t)(ch->beat_style / 20U);
            if (geo == 19U) {
                ch->px_cursor[0] = (uint16_t)((ch->beat_step * 37U + 13U) % n0);
                ch->px_cursor[1] = (uint16_t)((ch->beat_step * 29U + 7U) % n1);
            }
            if (route == 0U) {
                ch->hit_pin = (bass_hit && (ch->beat_step % 3U) == 0U && num_outputs >= 2) ? 1U : 0U;
                ch->hit_mode = geo;
            } else if (route == 1U) {
                if (bass_hit && (ch->beat_step % 4U) == 0U && num_outputs >= 2) { ch->hit_pin = 1U; ch->hit_mode = 0U; }
                else { ch->hit_pin = 0U; ch->hit_mode = ((ch->beat_step % 2U) == 0U) ? geo : ((geo == 1U) ? 2U : 1U); }
            } else if (route == 2U) {
                ch->hit_pin = (num_outputs >= 2) ? 2U : 0U;
                ch->hit_mode = geo;
            } else if (route == 3U) {
                if (ch->stereo_enabled && fabsf(sbal) > 0.20f) {
                    ch->hit_pin = 0U;
                    ch->hit_mode = (sbal < 0.0f) ? 4U : 5U;
                } else {
                    ch->hit_pin = (num_outputs >= 2) ? (uint8_t)(ch->beat_step % 2U) : 0U;
                    ch->hit_mode = ch->swap_lr ? ((geo == 4U) ? 5U : ((geo == 5U) ? 4U : geo)) : geo;
                }
            } else {
                ch->hit_pin = (num_outputs >= 2) ? (uint8_t)(ch->beat_step % 2U) : 0U;
                ch->hit_mode = ((ch->beat_step % 2U) == 0U) ? geo : 0U;
            }
        }
        ch->auto_wled_active = false;
        return;
    } else {
        ch->auto_wled_active = false;
    }

    for (uint8_t o = 0; o < num_outputs; ++o) {
        if (!outputs[o].enabled || outputs[o].solid_override) continue;
        vyra_rgb_t col = (o == 0) ? c_pri : c_sec;

        float band_energy = feat->combined_energy;
        if (outputs[o].freq_zone == VYRA_FREQ_BASS) {
            band_energy = fmaxf(feat->sub_bass, feat->bass);
            if (band_energy < 0.09f) continue;
        } else if (outputs[o].freq_zone == VYRA_FREQ_MID) {
            /* Vocals / Talking sounds (250 Hz - 3.5 kHz): dark when silent, crisp bar on speech */
            band_energy = fmaxf(feat->low_mid, fmaxf(feat->mid, feat->upper_mid * 0.85f));
            if (band_energy < 0.06f) continue;
        } else if (outputs[o].freq_zone == VYRA_FREQ_TREBLE) {
            band_energy = fmaxf(feat->upper_mid, fmaxf(feat->presence, feat->treble));
            if (band_energy < 0.07f) continue;
        }
        float bright = fminf(1.0f, ((feat->beat_detected || pred_beat) ? 0.58f : 0.35f) + band_energy * ch->intensity * 1.45f);

        if (outputs[o].freq_zone == VYRA_FREQ_BASS || ch->mode == VYRA_MODE_BASS) {
            if (ch->mode == VYRA_MODE_AUTOMATIC && !(ch->stereo_enabled && ch->stereo_mode == VYRA_STEREO_DUAL_OUTPUT_SPLIT)) {
                /* In Automatic mode, Pin 2 / Bass zone runs the flowing pattern; only add subtle bass comets on strong drops */
                if ((feat->beat_detected || pred_beat) && feat->sub_bass > 0.36f) {
                    bool from_left = (s_step_idx % 2U == 0U);
                    spawn_cluster(ch, outputs[o].output_id, from_left ? 0.08f : 0.92f, 0.22f,
                                  col, bright * 0.85f, from_left ? 1.8f : -1.8f, 220.0f, VYRA_PATTERN_LINEAR, bal);
                }
            } else {
                /* Dedicated Bass Mode: flowing center-out pulse instead of static blink */
                spawn_cluster(ch, outputs[o].output_id, 0.50f, 0.26f + 0.35f * band_energy, col, bright, 0.0f,
                              190.0f, VYRA_PATTERN_EXPAND, bal);
            }
            continue;
        }

        if (outputs[o].freq_zone == VYRA_FREQ_MID) {
            /* Vocals / Talk: crisp moving bar across the strip */
            bool from_left = (s_step_idx % 2U == 0U);
            spawn_cluster(ch, outputs[o].output_id, from_left ? 0.14f : 0.86f, 0.22f,
                          col, bright, from_left ? 1.6f : -1.6f, 185.0f, VYRA_PATTERN_LINEAR, bal);
            continue;
        }

        /* Strong stereo pan overrides center patterns */
        if (sm != VYRA_STEREO_COMBINED_MONO && fabsf(bal) > 0.20f && outputs[o].freq_zone == VYRA_FREQ_ALL) {
            float pan_pos = 0.5f + 0.40f * bal * ch->stereo_separation;
            float vel = (bal >= 0.0f) ? 0.65f : -0.65f;
            spawn_cluster(ch, outputs[o].output_id, pan_pos, 0.18f + 0.16f * band_energy,
                          col, bright, vel, 175.0f, VYRA_PATTERN_PAN_FOLLOW, bal);
            continue;
        }

        if (outputs[o].freq_zone == VYRA_FREQ_TREBLE) {
            float pos = 0.10f + 0.80f * fmodf((float)s_step_idx * 0.43f, 1.0f);
            spawn_cluster(ch, outputs[o].output_id, pos, 0.10f + 0.08f * band_energy,
                          c_sec, bright, (s_step_idx % 2U == 0U) ? 1.5f : -1.5f, 140.0f, VYRA_PATTERN_LINEAR, bal);
        } else if (ch->mode == VYRA_MODE_VIBE) {
            float pos = 0.15f + 0.70f * fmodf((float)s_step_idx * 0.37f, 1.0f);
            spawn_cluster(ch, outputs[o].output_id, pos, 0.20f, col, bright * 0.85f,
                          (s_step_idx % 2U == 0U) ? 0.45f : -0.45f, 300.0f, VYRA_PATTERN_PING_PONG, bal);
        } else if (ch->mode == VYRA_MODE_AUTOMATIC) {
            /* In Automatic mode, only add crisp traveling comet accents on beats (pattern engine drives the base choreography) */
            if (feat->beat_detected || pred_beat) {
                bool from_left = (s_step_idx % 2U == 0U);
                spawn_cluster(ch, outputs[o].output_id, from_left ? 0.06f : 0.94f, 0.14f,
                              c_sec, bright * 0.75f, from_left ? 2.1f : -2.1f, 210.0f, VYRA_PATTERN_LINEAR, bal);
            }
        } else if (ch->mode == VYRA_MODE_RAVE || state == VYRA_STATE_DROP) {
            /* Drop / Rave: Video-style Top bar vs Twin Side bars alternating, or full flash on heavy sub-bass */
            if ((feat->beat_detected || pred_beat) && feat->sub_bass > 0.34f) {
                spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f, col, bright, 0.0f,
                              135.0f, VYRA_PATTERN_STATIC, bal);
            } else if ((s_step_idx % 2U) == 0U) {
                spawn_cluster(ch, outputs[o].output_id, 0.50f, 0.34f, c_pri, bright, 0.0f,
                              140.0f, VYRA_PATTERN_STATIC, bal);
            } else {
                spawn_cluster(ch, outputs[o].output_id, 0.14f, 0.22f, c_sec, bright, 0.0f,
                              140.0f, VYRA_PATTERN_STATIC, -0.5f);
                spawn_cluster(ch, outputs[o].output_id, 0.86f, 0.22f, c_sec, bright, 0.0f,
                              140.0f, VYRA_PATTERN_STATIC, 0.5f);
            }
        } else if (phase == 0U) {
            /* Crisp Left / Center / Right alternating bars with pure black gaps */
            uint8_t sec = (uint8_t)(s_step_idx % 3U);
            float pos = (sec == 0U) ? 0.16f : ((sec == 1U) ? 0.50f : 0.84f);
            spawn_cluster(ch, outputs[o].output_id, pos, 0.22f, col, bright, 0.0f,
                          165.0f, VYRA_PATTERN_STATIC, bal);
        } else if (phase == 1U) {
            /* Fast perimeter comets from alternating ends */
            bool from_left = (s_step_idx % 2U == 0U);
            spawn_cluster(ch, outputs[o].output_id, from_left ? 0.06f : 0.94f, 0.14f,
                          col, bright, from_left ? 1.75f : -1.75f, 220.0f, VYRA_PATTERN_LINEAR, bal);
        } else if (phase == 2U) {
            /* Symmetrical twin bars with dark center gap */
            spawn_cluster(ch, outputs[o].output_id, 0.20f, 0.18f, c_pri, bright, -0.55f, 175.0f, VYRA_PATTERN_LINEAR, -0.5f);
            spawn_cluster(ch, outputs[o].output_id, 0.80f, 0.18f, c_sec, bright, 0.55f, 175.0f, VYRA_PATTERN_LINEAR, 0.5f);
        } else {
            /* Alternating Left / Right halves */
            float pos = (s_step_idx % 2U == 0U) ? 0.24f : 0.76f;
            spawn_cluster(ch, outputs[o].output_id, pos, 0.30f, col, bright, 0.0f, 165.0f, VYRA_PATTERN_EXPAND, bal);
        }
    }
}

static vyra_rgb_t eval_wled_pixel(uint8_t pat, float u, uint16_t idx, float t, uint8_t pal,
                                  uint8_t output_id,
                                  float inten, bool audio_live, float audio_mul, const vyra_choreo_t *ch) {
    float v = 0.0f;
    float arm_off = (float)output_id * 0.50f;
    vyra_rgb_t c = sample_palette(pal, t * 0.25f + u + arm_off);
    switch (pat) {
                case 0: { /* Rainbow Cycle */
                    v = 0.90f;
                    c = hsv_rgb(u + t * 0.45f + arm_off, 1.0f, 1.0f);
                    break;
                }
                case 1: { /* Colorwipe */
                    float cyc = fmodf(t * 0.8f, 2.0f);
                    bool lit = (cyc < 1.0f) ? (u <= cyc) : (u >= (cyc - 1.0f));
                    v = lit ? 0.92f : 0.0f;
                    c = sample_palette(pal, floorf(t * 0.4f) * 0.27f);
                    break;
                }
                case 2: { /* Theater Chase */
                    uint32_t step = (uint32_t)(t * 8.0f);
                    v = (((uint32_t)idx + step) % 3U == 0U) ? 0.95f : 0.0f;
                    c = sample_palette(pal, t * 0.25f + u * 0.5f + arm_off);
                    break;
                }
                case 3: { /* Comet / Sinelon */
                    float tail = 0.22f * inten;
                    float head = fmodf(t * 1.4f, 1.0f);
                    float d = head - u;
                    if (d < 0.0f) d += 1.0f;
                    v = (d < tail) ? (1.0f - d / tail) : 0.0f;
                    c = sample_palette(pal, t * 0.3f);
                    break;
                }
                case 4: { /* Twinklefox */
                    uint32_t h = (uint32_t)(idx * 73856093U) ^ (uint32_t)(output_id * 19349663U);
                    float phase_px = (float)(h & 0xFFU) / 255.0f * 6.283f;
                    float wave = 0.5f + 0.5f * sinf(t * 3.8f + phase_px);
                    float thr = fmaxf(0.15f, 0.65f - 0.25f * inten);
                    v = (wave > thr) ? powf((wave - thr) / (1.0f - thr), 1.6f) : 0.0f;
                    c = sample_palette(pal, (float)((h >> 8) & 0xFFU) / 255.0f);
                    break;
                }
                case 5: { /* Juggle (3 Weaving Dots) */
                    float w_dot = 0.09f * inten;
                    v = 0.0f;
                    for (int k = 0; k < 3; ++k) {
                        float dp = 0.5f + 0.46f * sinf(t * (2.2f + 0.7f * k) + (float)k * 2.1f + arm_off * 2.0f);
                        float d = fabsf(u - dp);
                        if (d < w_dot) {
                            float lv = 1.0f - d / w_dot;
                            if (lv > v) { v = lv; c = sample_palette(pal, (float)k * 0.33f + t * 0.15f); }
                        }
                    }
                    break;
                }
                case 6: { /* Larson Scanner (Cylon) */
                    float w_sc = 0.14f * inten;
                    float pos = 0.5f + 0.45f * sinf(t * 3.14159f * 2.0f);
                    float d = fabsf(u - pos);
                    v = (d < w_sc) ? (1.0f - d / w_sc) : 0.0f;
                    c = sample_palette(pal, t * 0.2f + arm_off);
                    break;
                }
                case 7: { /* Fire 2012 */
                    uint32_t h = (uint32_t)(idx * 2654435761U) ^ (uint32_t)(t * 14.0f) ^ (uint32_t)(output_id * 97U);
                    float flick = 0.50f + 0.50f * ((float)(h & 0xFFU) / 255.0f);
                    float boost = audio_live ? (0.45f + ch->latest_bass * 1.15f) : (0.75f * inten);
                    float heat = fminf(1.0f, fmaxf(0.0f, (1.0f - u * 0.72f) * flick * boost));
                    v = heat;
                    c = (vyra_rgb_t){255, (uint8_t)(heat * 145.0f), (uint8_t)(heat * heat * 35.0f)};
                    break;
                }
                case 8: { /* Fireworks */
                    float cyc = fmodf(t * 1.1f + arm_off, 1.0f);
                    float center = 0.2f + 0.6f * fmodf(floorf(t * 1.1f + arm_off) * 0.37f, 1.0f);
                    float rad = cyc * 0.48f;
                    float d = fabsf(fabsf(u - center) - rad);
                    float w_fw = 0.08f * inten;
                    v = (d < w_fw) ? (1.0f - d / w_fw) * (1.0f - cyc * 0.65f) : 0.0f;
                    c = sample_palette(pal, floorf(t * 1.1f + arm_off) * 0.31f);
                    break;
                }
                case 9: { /* Meteor Rain */
                    float w_met = 0.24f * inten;
                    float m = fmodf(u * 3.0f - t * 2.2f + arm_off * 2.0f, 1.0f);
                    if (m < 0.0f) m += 1.0f;
                    v = (m < w_met) ? (1.0f - m / w_met) : 0.0f;
                    c = sample_palette(pal, u + t * 0.2f);
                    break;
                }
                case 10: { /* Ripple */
                    float cyc = fmodf(t * 1.3f, 1.0f);
                    float d = fabsf(fabsf(u - 0.5f) - cyc * 0.5f);
                    float w_rp = 0.10f * inten;
                    v = (d < w_rp) ? (1.0f - d / w_rp) * (1.0f - cyc * 0.5f) : 0.0f;
                    c = sample_palette(pal, cyc + t * 0.2f + arm_off);
                    break;
                }
                case 11: { /* Candle Flicker */
                    uint32_t h = (uint32_t)(idx * 1664525U) ^ (uint32_t)(t * 11.0f) ^ (uint32_t)(output_id * 313U);
                    v = 0.55f + 0.45f * ((float)(h & 0xFFU) / 255.0f);
                    c = (vyra_rgb_t){255, (uint8_t)(120 + 50 * v), (uint8_t)(20 + 20 * v)};
                    break;
                }
                case 12: { /* Strobe / Sparkle */
                    uint32_t tick = (uint32_t)(t * 12.0f);
                    v = (tick % 3U == 0U) ? 1.0f : 0.0f;
                    c = sample_palette(pal, (float)(tick / 3U) * 0.27f + arm_off);
                    break;
                }
                case 13: { /* Breathing Pulse */
                    v = 0.08f + 0.92f * (0.5f + 0.5f * sinf(t * 3.14159f * 2.0f + arm_off * 1.2f));
                    c = sample_palette(pal, t * 0.15f + arm_off);
                    break;
                }
                case 14: { /* Alternating Sections */
                    int step = (int)(t * 2.0f) % 2;
                    int seg = (int)(u * 4.0f);
                    v = ((seg % 2) == step) ? 0.95f : 0.0f;
                    c = sample_palette(pal, (float)step * 0.5f + arm_off);
                    break;
                }
                case 15: { /* Warm Festive Glow */
                    float sh = 0.55f + 0.45f * sinf(t * 4.0f + u * 6.28f + arm_off * 1.3f);
                    v = sh;
                    c = (vyra_rgb_t){255, (uint8_t)(165 + 45 * sh), (uint8_t)(60 + 40 * sh)};
                    break;
                }
                case 16: { /* Bouncing Balls */
                    v = 0.0f;
                    for (int b = 0; b < 3; ++b) {
                        float phase = fmodf(t * (0.9f + 0.25f * b) + (float)b * 0.33f + arm_off, 1.0f);
                        float h = 4.0f * phase * (1.0f - phase);
                        float d = fabsf(u - h);
                        if (d < 0.09f * inten) {
                            float lv = 1.0f - d / (0.09f * inten);
                            if (lv > v) { v = lv; c = sample_palette(pal, (float)b * 0.33f + t * 0.1f); }
                        }
                    }
                    break;
                }
                case 17: { /* Plasma / Flow */
                    float w1 = sinf(u * 8.0f + t * 2.5f + arm_off * 3.0f);
                    float w2 = sinf(u * 13.0f - t * 1.8f);
                    float p = 0.5f + 0.25f * (w1 + w2);
                    v = 0.35f + 0.65f * p;
                    c = sample_palette(pal, p + t * 0.2f);
                    break;
                }
                case 18: { /* Rainbow Glitter */
                    v = 0.80f;
                    c = hsv_rgb(u + t * 0.5f + arm_off, 1.0f, 1.0f);
                    uint32_t h = (uint32_t)(idx * 747796405U) ^ (uint32_t)(t * 20.0f) ^ (uint32_t)(output_id * 17U);
                    if ((h & 0x3FU) == 0U) { v = 1.0f; c = (vyra_rgb_t){255, 255, 255}; }
                    break;
                }
                case 19: { /* Center VU / Gravimeter */
                    float level = audio_live ? fminf(1.0f, 0.15f + ch->latest_energy * 1.4f + ch->beat_flash * 0.35f)
                                             : (0.25f + 0.70f * (0.5f + 0.5f * sinf(t * 3.5f + arm_off)));
                    float dist = fabsf(u - 0.5f) * 2.0f;
                    v = (dist <= level) ? (1.0f - dist * 0.3f) : 0.0f;
                    c = sample_palette(pal, dist * 0.7f + t * 0.15f);
                    break;
                }
                case 20: { /* Pacifica Ocean */
                    float w1 = 0.5f + 0.5f * sinf(u * 9.0f + t * 1.6f + arm_off * 2.0f);
                    float w2 = 0.5f + 0.5f * sinf(u * 5.0f - t * 1.1f);
                    v = 0.35f + 0.65f * (w1 * 0.6f + w2 * 0.4f);
                    c = (vyra_rgb_t){(uint8_t)(10 + 30 * w2), (uint8_t)(90 + 130 * w1), (uint8_t)(160 + 95 * v)};
                    break;
                }
                case 21: { /* Color Waves */
                    float w = 0.5f + 0.5f * sinf(u * 6.283f * 2.0f - t * 2.2f + arm_off * 3.0f);
                    v = 0.25f + 0.75f * w;
                    c = hsv_rgb(u * 0.6f + t * 0.25f + w * 0.2f, 0.95f, 1.0f);
                    break;
                }
                case 22: { /* Dissolve / Sparkle Fade */
                    uint32_t h = (uint32_t)(idx * 2246822519U) ^ (uint32_t)(output_id * 3266489917U);
                    uint32_t tick = (uint32_t)(t * 16.0f + (float)(h & 0xFFU));
                    uint32_t r = ((h ^ (tick * 668265263U)) >> 16) & 0xFFU;
                    v = (r > (uint32_t)(210 - 60 * inten)) ? ((float)(r - 120) / 135.0f) : 0.0f;
                    c = sample_palette(pal, (float)(h & 0xFFU) / 255.0f + t * 0.1f);
                    break;
                }
                case 23: { /* Dual Comet Clash */
                    float p1 = fmodf(t * 0.9f, 1.0f);
                    float p2 = 1.0f - p1;
                    float d = fminf(fabsf(u - p1), fabsf(u - p2));
                    float w = 0.14f * inten;
                    v = (d < w) ? (1.0f - d / w) : 0.0f;
                    c = sample_palette(pal, (fabsf(u - p1) < fabsf(u - p2)) ? 0.15f : 0.65f);
                    break;
                }
                case 24: { /* Aurora Borealis */
                    float w1 = 0.5f + 0.5f * sinf(u * 7.0f + t * 1.4f + arm_off);
                    float w2 = 0.5f + 0.5f * sinf(u * 11.0f - t * 0.9f);
                    v = 0.25f + 0.75f * (w1 * 0.65f + w2 * 0.35f);
                    c = (vyra_rgb_t){(uint8_t)(25 + 95 * w2), (uint8_t)(160 + 95 * w1), (uint8_t)(110 + 130 * w2)};
                    break;
                }
                case 25: { /* Cyber Scanner */
                    float pos = 0.5f + 0.48f * sinf(t * 2.4f + arm_off);
                    float d = fabsf(u - pos);
                    v = (d < 0.08f) ? (1.0f - d / 0.08f) : 0.04f;
                    c = (d < 0.08f) ? sample_palette(pal, 0.6f) : sample_palette(pal, 0.1f);
                    break;
                }
                case 26: { /* Heart Beat */
                    float ph = fmodf(t * 1.15f, 1.0f);
                    float p1 = expf(-powf((ph - 0.15f) * 14.0f, 2.0f));
                    float p2 = 0.75f * expf(-powf((ph - 0.34f) * 16.0f, 2.0f));
                    v = fminf(1.0f, 0.06f + p1 + p2);
                    c = (vyra_rgb_t){255, 25, 65};
                    break;
                }
                case 27: { /* Lava Lamp */
                    float b1 = 0.5f + 0.5f * sinf(u * 4.5f + t * 0.7f);
                    float b2 = 0.5f + 0.5f * cosf(u * 6.5f - t * 0.5f + arm_off);
                    float m = b1 * b2;
                    v = 0.20f + 0.80f * m;
                    c = sample_palette(pal, m * 0.8f + 0.1f);
                    break;
                }
                case 28: { /* Matrix Rain */
                    float drop = fmodf(t * 1.1f + (float)((idx * 37U) % 10U) * 0.1f, 1.0f);
                    float d = fmodf(1.0f + u - drop, 1.0f);
                    v = (d < 0.25f) ? (1.0f - d / 0.25f) : 0.0f;
                    c = (d < 0.04f) ? (vyra_rgb_t){210, 255, 220} : (vyra_rgb_t){0, 235, 70};
                    break;
                }
                case 29: { /* Police Strobe */
                    uint32_t step = (uint32_t)(t * 10.0f);
                    bool left = (u < 0.5f);
                    bool flash = ((step % 4U) < 2U) ? left : !left;
                    v = (flash && (step % 2U == 0U)) ? 1.0f : 0.0f;
                    c = left ? (vyra_rgb_t){255, 20, 20} : (vyra_rgb_t){20, 90, 255};
                    break;
                }
                case 30: { /* Lightning Storm */
                    uint32_t tk = (uint32_t)(t * 18.0f);
                    uint32_t h = (tk * 2654435761U) ^ (uint32_t)(output_id * 97U);
                    bool bolt = ((h & 0x1FU) == 0U) || ((h & 0x3FU) == 1U);
                    uint32_t seg = (h >> 8) & 3U;
                    bool in_seg = ((uint32_t)(u * 4.0f) == seg);
                    v = (bolt && in_seg) ? 1.0f : 0.04f;
                    c = (bolt && in_seg) ? (vyra_rgb_t){220, 245, 255} : (vyra_rgb_t){20, 30, 80};
                    break;
                }
                case 31: { /* Prism Wave */
                    float w = 0.5f + 0.5f * sinf(u * 12.56f - t * 3.0f + arm_off * 2.0f);
                    v = w * w;
                    c = hsv_rgb(u + t * 0.35f, 1.0f, 1.0f);
                    break;
                }
                case 32: { /* Duotone Sweep */
                    float cyc = fmodf(t * 0.7f + arm_off, 2.0f);
                    float edge = (cyc < 1.0f) ? cyc : (2.0f - cyc);
                    v = 0.92f;
                    c = (u <= edge) ? sample_palette(pal, 0.15f) : sample_palette(pal, 0.65f);
                    break;
                }
                case 33: { /* Starlight Drift */
                    uint32_t h = (uint32_t)(idx * 374761393U) ^ (uint32_t)(output_id * 668265263U);
                    float tw = 0.5f + 0.5f * sinf(t * (2.5f + (float)(h & 7U) * 0.4f) + (float)(h & 0xFFU));
                    v = (tw > 0.82f) ? 1.0f : 0.12f;
                    c = (tw > 0.82f) ? (vyra_rgb_t){245, 250, 255} : (vyra_rgb_t){24, 38, 110};
                    break;
                }
                case 34: { /* Neon Pulse Bars */
                    int bar = (int)(u * 3.0f);
                    float local = fmodf(u * 3.0f, 1.0f);
                    float p = 0.5f + 0.5f * sinf(t * 4.5f + (float)bar * 2.094f + arm_off);
                    v = (fabsf(local - 0.5f) < 0.36f) ? p : 0.0f;
                    c = sample_palette(pal, (float)bar * 0.33f + t * 0.1f);
                    break;
                }
                case 35: { /* Center Burst */
                    float cyc = fmodf(t * 1.1f, 1.0f);
                    float d = fabsf(fabsf(u - 0.5f) * 2.0f - cyc);
                    v = (d < 0.16f) ? (1.0f - d / 0.16f) : 0.0f;
                    c = sample_palette(pal, cyc + arm_off);
                    break;
                }
                case 36: { /* Reverse Implosion */
                    float cyc = 1.0f - fmodf(t * 1.1f, 1.0f);
                    float d = fabsf(fabsf(u - 0.5f) * 2.0f - cyc);
                    v = (d < 0.16f) ? (1.0f - d / 0.16f) : 0.0f;
                    c = sample_palette(pal, (1.0f - cyc) + arm_off);
                    break;
                }
                case 37: { /* Glitch Spark */
                    uint32_t tk = (uint32_t)(t * 22.0f);
                    uint32_t h = ((uint32_t)idx * 1103515245U) ^ (tk * 12345U) ^ (uint32_t)(output_id * 51U);
                    v = ((h & 0x0FU) < 3U) ? 1.0f : 0.0f;
                    c = sample_palette(pal, (float)((h >> 8) & 0xFFU) / 255.0f);
                    break;
                }
                case 38: { /* Golden Sunset */
                    float s = 0.5f + 0.5f * sinf(u * 4.0f - t * 0.9f + arm_off);
                    v = 0.45f + 0.55f * s;
                    c = (vyra_rgb_t){255, (uint8_t)(75 + 115 * s), (uint8_t)(20 + 60 * (1.0f - s))};
                    break;
                }
                case 39: { /* Candy Cane */
                    uint32_t sh = (uint32_t)(idx + (uint16_t)(t * 6.0f));
                    bool tone = ((sh / 3U) % 2U) == 0U;
                    v = 0.92f;
                    c = tone ? sample_palette(pal, 0.12f) : sample_palette(pal, 0.62f);
                    break;
                }
                case 40: { /* Hyper Chase */
                    uint32_t step = (uint32_t)(t * 18.0f);
                    v = (((idx + step) % 5U) < 2U) ? 1.0f : 0.0f;
                    c = sample_palette(pal, u * 0.5f + t * 0.4f + arm_off);
                    break;
                }
                case 41: { /* Emerald City */
                    float w = 0.5f + 0.5f * sinf(u * 10.0f + t * 2.1f + arm_off);
                    v = 0.30f + 0.70f * w;
                    c = (vyra_rgb_t){(uint8_t)(10 + 70 * w), (uint8_t)(180 + 75 * w), (uint8_t)(60 + 90 * w)};
                    break;
                }
                case 42: { /* Velvet Breathing */
                    float b = 0.05f + 0.95f * powf(0.5f + 0.5f * sinf(t * 1.8f + arm_off), 2.0f);
                    v = b;
                    c = (vyra_rgb_t){155, 45, 225};
                    break;
                }
                case 43: { /* RGB Strobe */
                    uint32_t tk = (uint32_t)(t * 9.0f);
                    uint32_t ph = tk % 3U;
                    v = ((tk % 2U) == 0U) ? 1.0f : 0.15f;
                    c = (ph == 0U) ? (vyra_rgb_t){255, 25, 25} : ((ph == 1U) ? (vyra_rgb_t){25, 255, 60} : (vyra_rgb_t){35, 110, 255});
                    break;
                }
                case 44: { /* Fire & Ice */
                    float split = 0.5f + 0.15f * sinf(t * 1.5f);
                    bool fire = (u < split);
                    float fl = 0.55f + 0.45f * sinf(u * 14.0f + t * 6.0f);
                    v = fl;
                    c = fire ? (vyra_rgb_t){255, (uint8_t)(80 + 90 * fl), 15} : (vyra_rgb_t){20, (uint8_t)(170 + 80 * fl), 255};
                    break;
                }
                case 45: { /* Ping Pong Duotone */
                    float cyc = fmodf(t * 1.2f, 2.0f);
                    float pos = (cyc < 1.0f) ? cyc : (2.0f - cyc);
                    float d = fabsf(u - pos);
                    v = (d < 0.12f) ? (1.0f - d / 0.12f) : 0.0f;
                    c = sample_palette(pal, (cyc < 1.0f) ? 0.15f : 0.65f);
                    break;
                }
                case 46: { /* Tri-Zone Alternator */
                    uint32_t sec = ((uint32_t)(t * 3.5f) + output_id) % 3U;
                    uint32_t zone = (uint32_t)(u * 3.0f);
                    if (zone > 2U) zone = 2U;
                    v = (zone == sec) ? 1.0f : 0.0f;
                    c = sample_palette(pal, (float)sec * 0.33f);
                    break;
                }
                case 47: { /* Vortex Spin */
                    float pos = fmodf(t * 0.7f + 0.25f * sinf(t * 1.8f) + arm_off, 1.0f);
                    float d = fabsf(u - pos);
                    if (d > 0.5f) d = 1.0f - d;
                    v = (d < 0.15f) ? (1.0f - d / 0.15f) : 0.05f;
                    c = sample_palette(pal, pos + t * 0.2f);
                    break;
                }
                case 48: { /* Electric Arc */
                    uint32_t tk = (uint32_t)(t * 15.0f);
                    float center = fmodf((float)((tk * 73U) % 100U) / 100.0f, 1.0f);
                    float d = fabsf(u - center);
                    v = (d < 0.14f) ? (1.0f - d / 0.14f) : 0.0f;
                    c = (d < 0.04f) ? (vyra_rgb_t){255, 255, 255} : (vyra_rgb_t){0, 215, 255};
                    break;
                }
                case 49: { /* Sunset Sparkle */
                    v = 0.55f;
                    c = (vyra_rgb_t){255, 95, 45};
                    uint32_t h = (uint32_t)(idx * 2654435761U) ^ (uint32_t)(t * 16.0f);
                    if ((h & 0x1FU) == 0U) { v = 1.0f; c = (vyra_rgb_t){255, 230, 120}; }
                    break;
                }
                case 50: { /* Midnight Indigo */
                    float w = 0.5f + 0.5f * sinf(u * 6.283f - t * 1.4f + arm_off);
                    v = 0.22f + 0.78f * powf(w, 2.0f);
                    c = (w > 0.75f) ? (vyra_rgb_t){34, 211, 238} : (vyra_rgb_t){45, 35, 165};
                    break;
                }
                case 51: { /* Festival Marquee */
                    uint32_t step = (uint32_t)(t * 5.0f);
                    bool on = (((idx / 3U) + step) % 2U) == 0U;
                    v = on ? 0.95f : 0.08f;
                    c = on ? (vyra_rgb_t){255, 190, 45} : (vyra_rgb_t){215, 40, 165};
                    break;
                }
                case 52: { /* Laser Grid */
                    float p = fmodf(u * 3.0f - t * 2.8f + arm_off, 1.0f);
                    if (p < 0.0f) p += 1.0f;
                    v = (p < 0.14f) ? (1.0f - p / 0.14f) : 0.0f;
                    c = (p < 0.05f) ? (vyra_rgb_t){255, 255, 255} : sample_palette(pal, 0.25f);
                    break;
                }
                case 53: { /* Thermal Heat */
                    float h = 0.5f + 0.5f * sinf(u * 5.5f + t * 1.9f + arm_off);
                    v = 0.20f + 0.80f * h;
                    c = (vyra_rgb_t){(uint8_t)(255 * fminf(1.0f, h * 1.4f)), (uint8_t)(220 * powf(h, 2.0f)), (uint8_t)(180 * powf(h, 4.0f))};
                    break;
                }
                case 54: { /* Grand Finale */
                    float p1 = fmodf(t * 1.3f, 1.0f);
                    float p2 = 1.0f - p1;
                    float d = fminf(fabsf(u - p1), fabsf(u - p2));
                    v = (d < 0.12f) ? 1.0f : (0.18f + 0.25f * sinf(u * 12.0f + t * 4.0f));
                    uint32_t h = (uint32_t)(idx * 747796405U) ^ (uint32_t)(t * 18.0f);
                    if ((h & 0x1FU) == 0U) v = 1.0f;
                    c = sample_palette(pal, u + t * 0.4f + arm_off);
                    break;
                }
                case 55: { /* Dual Scanner */
                    float p1 = 0.5f + 0.48f * sinf(t * 2.5f + arm_off);
                    float p2 = 1.0f - p1;
                    float d = fminf(fabsf(u - p1), fabsf(u - p2));
                    v = (d < 0.09f) ? (1.0f - d / 0.09f) : 0.05f;
                    c = sample_palette(pal, (fabsf(u - p1) < fabsf(u - p2)) ? 0.15f : 0.65f);
                    break;
                }
                case 56: { /* Cyber Rain */
                    float dr = fmodf(t * 1.5f + (float)((idx * 23U) % 7U) * 0.14f, 1.0f);
                    float d = fmodf(1.0f + u - dr, 1.0f);
                    v = (d < 0.20f) ? (1.0f - d / 0.20f) : 0.0f;
                    c = sample_palette(pal, (d < 0.04f) ? 0.75f : 0.20f);
                    break;
                }
                case 57: { /* Quad Comet */
                    float d = 1.0f;
                    for (int k = 0; k < 4; ++k) {
                        float pk = fmodf(t * 0.85f + (float)k * 0.25f + arm_off, 1.0f);
                        d = fminf(d, fabsf(u - pk));
                    }
                    v = (d < 0.10f) ? (1.0f - d / 0.10f) : 0.0f;
                    c = sample_palette(pal, u + t * 0.3f);
                    break;
                }
                case 58: { /* Breathing Duotone */
                    float ph = 0.5f + 0.5f * sinf(t * 2.2f + arm_off * 1.5f);
                    v = 0.10f + 0.90f * ph;
                    c = sample_palette(pal, (sinf(t * 1.1f) > 0.0f) ? 0.15f : 0.65f);
                    break;
                }
                case 59: { /* Strobe Matrix */
                    uint32_t tk = (uint32_t)(t * 14.0f);
                    uint32_t h = (idx * 2654435761U) ^ (tk * 1597334677U);
                    v = ((h & 0x07U) == 0U) ? 1.0f : 0.0f;
                    c = sample_palette(pal, (float)((h >> 8) & 0xFFU) / 255.0f);
                    break;
                }
                case 60: { /* Neon Wave */
                    float w = 0.5f + 0.5f * sinf(u * 15.7f - t * 3.8f + arm_off);
                    v = powf(w, 2.2f);
                    c = sample_palette(pal, u * 0.5f + w * 0.5f);
                    break;
                }
                case 61: { /* Prism Split */
                    bool lf = (u < 0.5f);
                    float w = 0.5f + 0.5f * sinf(t * 3.5f + (lf ? 0.0f : 3.14159f));
                    v = 0.15f + 0.85f * w;
                    c = sample_palette(pal, lf ? 0.12f : 0.62f);
                    break;
                }
                case 62: { /* Emerald Pulse */
                    float d = fabsf(u - 0.5f) * 2.0f;
                    float w = 0.5f + 0.5f * sinf(t * 3.2f - d * 4.0f);
                    v = w;
                    c = (vyra_rgb_t){(uint8_t)(20 * w), (uint8_t)(220 * w), (uint8_t)(120 * w)};
                    break;
                }
                case 63: { /* Sunset Horizon */
                    float g = u;
                    v = 0.65f + 0.35f * sinf(t * 1.5f + u * 3.14f);
                    c = (vyra_rgb_t){255, (uint8_t)(60 + 140 * (1.0f - g)), (uint8_t)(40 + 160 * g)};
                    break;
                }
                case 64: { /* Ice Sparkle */
                    uint32_t h = (idx * 747796405U) ^ (uint32_t)(t * 15.0f);
                    v = ((h & 0x0FU) == 0U) ? 1.0f : 0.18f;
                    c = (v > 0.5f) ? (vyra_rgb_t){255, 255, 255} : (vyra_rgb_t){34, 211, 238};
                    break;
                }
                case 65: { /* Firestorm */
                    float fl = 0.5f + 0.5f * sinf(u * 18.0f + t * 8.0f + arm_off);
                    v = 0.30f + 0.70f * fl;
                    c = (vyra_rgb_t){255, (uint8_t)(40 + 140 * fl), 10};
                    break;
                }
                case 66: { /* Ocean Deep */
                    float w = 0.5f + 0.5f * sinf(u * 8.0f + t * 1.2f + arm_off);
                    v = 0.20f + 0.80f * w;
                    c = (vyra_rgb_t){10, (uint8_t)(80 + 140 * w), (uint8_t)(160 + 95 * w)};
                    break;
                }
                case 67: { /* Laser Bounce */
                    float cyc = fmodf(t * 1.6f, 2.0f);
                    float pos = (cyc < 1.0f) ? cyc : (2.0f - cyc);
                    float d = fabsf(u - pos);
                    v = (d < 0.06f) ? 1.0f : 0.0f;
                    c = (d < 0.02f) ? (vyra_rgb_t){255, 255, 255} : sample_palette(pal, 0.30f);
                    break;
                }
                case 68: { /* Rave Grid */
                    uint32_t tk = (uint32_t)(t * 8.0f);
                    uint32_t seg = (uint32_t)(u * 8.0f);
                    v = (((seg + tk) % 3U) == 0U) ? 1.0f : 0.05f;
                    c = sample_palette(pal, (float)(seg % 4U) * 0.25f);
                    break;
                }
                case 69:
                default: { /* Concert Finale II */
                    float p1 = fmodf(t * 1.5f, 1.0f);
                    float p2 = 1.0f - p1;
                    float d = fminf(fabsf(u - p1), fabsf(u - p2));
                    v = (d < 0.14f) ? 1.0f : (0.12f + 0.30f * powf(0.5f + 0.5f * sinf(u * 10.0f - t * 5.0f), 2.0f));
                    c = sample_palette(pal, u * 0.7f + t * 0.5f + arm_off);
                    break;
                }
            }

    float s = fminf(1.0f, v * audio_mul);
    return (vyra_rgb_t){(uint8_t)(c.r * s), (uint8_t)(c.g * s), (uint8_t)(c.b * s)};
}

void vyra_choreo_render_output(const vyra_choreo_t *ch, const vyra_output_config_t *out,
                               vyra_rgb_t *pixel_buf) {
    uint16_t n = out->pixel_count;
    if (n == 0 || n > VYRA_MAX_PIXELS_PER_OUT) return;
    memset(pixel_buf, 0, n * sizeof(vyra_rgb_t));

    if (!out->enabled || ch->mode == VYRA_MODE_SLEEP) return;

    float out_scale = (float)out->brightness / 255.0f;
    if (out->solid_override || ch->mode == VYRA_MODE_STATIC) {
        vyra_rgb_t sc = out->solid_override ? out->solid_color : ch->static_color;
        for (uint16_t i = 0; i < n; ++i) {
            pixel_buf[i].r = (uint8_t)(sc.r * out_scale);
            pixel_buf[i].g = (uint8_t)(sc.g * out_scale);
            pixel_buf[i].b = (uint8_t)(sc.b * out_scale);
        }
        return;
    }

    if (ch->mode == VYRA_MODE_AUTOMATIC && !(ch->stereo_enabled && ch->stereo_mode == VYRA_STEREO_DUAL_OUTPUT_SPLIT)) {
        if (ch->hit_env > 0.03f && (ch->hit_pin == 2U || out->output_id == ch->hit_pin)) {
            vyra_rgb_t col = sample_palette(ch->palette_idx, (out->output_id == 0) ? 0.12f : 0.62f);
            float e = fminf(1.0f, ch->hit_env * ch->auto_inten) * out_scale;
            uint16_t cur = (out->output_id < 2) ? (ch->px_cursor[out->output_id] % n) : 0U;
            for (uint16_t i = 0; i < n; ++i) {
                uint16_t idx = out->reversed ? (uint16_t)(n - 1U - i) : i;
                float u = (n > 1U) ? ((float)idx / (float)(n - 1U)) : 0.5f;
                bool lit = false;
                if (ch->hit_mode == 0U) lit = true;
                else if (ch->hit_mode == 1U) lit = (u >= 0.30f && u <= 0.70f);
                else if (ch->hit_mode == 2U) lit = (u <= 0.24f || u >= 0.76f);
                else if (ch->hit_mode == 3U || ch->hit_mode == 19U) lit = (idx == cur);
                else if (ch->hit_mode == 4U) lit = (u <= 0.28f);
                else if (ch->hit_mode == 5U) lit = (u >= 0.72f);
                else if (ch->hit_mode == 6U) lit = (idx == cur || idx == (uint16_t)(n - 1U - cur));
                else if (ch->hit_mode == 7U) lit = (((int)(u * 6.0f) % 2) == 0);
                else if (ch->hit_mode == 8U) lit = (((int)(u * 6.0f) % 2) == 1);
                else if (ch->hit_mode == 9U) {
                    float r = fmaxf(0.06f, (1.0f - ch->hit_env) * 0.55f);
                    lit = (fabsf(fabsf(u - 0.5f) - r) < 0.09f);
                } else if (ch->hit_mode == 10U) {
                    float r = fmaxf(0.04f, ch->hit_env * 0.50f);
                    lit = (fabsf(fabsf(u - 0.5f) - r) < 0.09f);
                } else if (ch->hit_mode == 11U) {
                    float r = (1.0f - ch->hit_env) * 0.48f;
                    lit = (fabsf(fabsf(u - 0.5f) - r) < 0.06f);
                } else if (ch->hit_mode == 12U) {
                    lit = ((uint32_t)(u * 4.0f) == (ch->beat_step % 4U));
                } else if (ch->hit_mode == 13U) {
                    lit = (abs((int)idx - (int)cur) <= 1);
                } else if (ch->hit_mode == 14U) {
                    lit = (idx == cur || idx == (uint16_t)((cur + n / 2U) % n));
                } else if (ch->hit_mode == 15U) {
                    lit = (((int)(u * 10.0f) % 2) == 0);
                } else if (ch->hit_mode == 16U) {
                    lit = (((int)(u * 10.0f) % 2) == 1);
                } else if (ch->hit_mode == 17U) {
                    lit = (u >= 0.25f && u <= 0.75f);
                } else if (ch->hit_mode == 18U) {
                    lit = (u <= 0.15f || u >= 0.85f);
                }
                if (lit) {
                    pixel_buf[i].r = (uint8_t)(col.r * e);
                    pixel_buf[i].g = (uint8_t)(col.g * e);
                    pixel_buf[i].b = (uint8_t)(col.b * e);
                }
            }
        }
        return;
    }

    if (ch->mode == VYRA_MODE_ANIMATED) {
        float t = ch->ambient_phase;
        uint8_t pal = ch->palette_idx;
        float inten = fmaxf(0.25f, fminf(1.60f, ch->intensity));
        bool audio_live = (ch->mode == VYRA_MODE_AUTOMATIC) || (ch->anim_audio_react && (ch->latest_energy > 0.02f || ch->beat_flash > 0.02f));
        float zone_e = (out->freq_zone == VYRA_FREQ_BASS) ? ch->latest_bass : ch->latest_energy;
        float audio_mul = audio_live ? fminf(1.25f, 0.20f + zone_e * 1.20f + ch->beat_flash * 0.55f) : 1.0f;
        uint8_t active_pat = (ch->mode == VYRA_MODE_AUTOMATIC)
                             ? ch->auto_wled_pat
                             : ((ch->anim_pattern == 255) ? ch->auto_pat_idx : ch->anim_pattern);
        float blend = ch->pat_blend;

        for (uint16_t i = 0; i < n; ++i) {
            uint16_t idx = out->reversed ? (uint16_t)(n - 1U - i) : i;
            float u = (n > 1U) ? ((float)idx / (float)(n - 1U)) : 0.5f;
            vyra_rgb_t c = eval_wled_pixel(active_pat, u, idx, t, pal, out->output_id, inten, audio_live, audio_mul, ch);
            if (blend < 0.999f) {
                vyra_rgb_t cp = eval_wled_pixel(ch->prev_anim_pat, u, idx, t, pal, out->output_id, inten, audio_live, audio_mul, ch);
                float ib = 1.0f - blend;
                c.r = (uint8_t)(cp.r * ib + c.r * blend);
                c.g = (uint8_t)(cp.g * ib + c.g * blend);
                c.b = (uint8_t)(cp.b * ib + c.b * blend);
            }
            pixel_buf[i].r = (uint8_t)(c.r * out_scale);
            pixel_buf[i].g = (uint8_t)(c.g * out_scale);
            pixel_buf[i].b = (uint8_t)(c.b * out_scale);
        }
        if (ch->mode == VYRA_MODE_ANIMATED) {
            return;
        }
    }

    for (int ci = 0; ci < VYRA_CLUSTER_POOL_SIZE; ++ci) {
        const vyra_cluster_t *c = &ch->pool[ci];
        if (!c->active || c->output_id != out->output_id) continue;

        float env = 1.0f;
        if (c->age_ms < c->attack_ms && c->attack_ms > 0.0f) {
            env = c->age_ms / c->attack_ms;
        } else {
            float rem = c->lifetime_ms - c->age_ms;
            if (rem < c->release_ms && c->release_ms > 0.0f) {
                env = fmaxf(0.0f, rem / c->release_ms);
            }
        }
        env *= c->brightness * out_scale;
        if (env <= 0.005f) continue;

        float center_px = c->position * (float)(n - 1U);
        float width_px = fmaxf(1.0f, roundf(c->width * (float)n));
        float half_w = width_px * 0.5f;
        int start_px = (int)floorf(center_px - half_w);
        int end_px = (int)ceilf(center_px + half_w);
        if (start_px < 0) start_px = 0;
        if (end_px >= (int)n) end_px = (int)n - 1;

        for (int px = start_px; px <= end_px; ++px) {
            float dist = fabsf((float)px - center_px) / fmaxf(half_w, 0.5f);
            if (dist > 1.0f) continue;
            float w = env * (1.0f - (dist * dist) * 0.65f);
            uint16_t dst = out->reversed ? (uint16_t)((n - 1) - px) : (uint16_t)px;
            uint16_t r = (uint16_t)pixel_buf[dst].r + (uint16_t)(c->color.r * w);
            uint16_t g = (uint16_t)pixel_buf[dst].g + (uint16_t)(c->color.g * w);
            uint16_t b = (uint16_t)pixel_buf[dst].b + (uint16_t)(c->color.b * w);
            pixel_buf[dst].r = (r > 255) ? 255 : (uint8_t)r;
            pixel_buf[dst].g = (g > 255) ? 255 : (uint8_t)g;
            pixel_buf[dst].b = (b > 255) ? 255 : (uint8_t)b;
        }
    }
}
