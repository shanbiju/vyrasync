#include "choreography/cluster_engine.h"
#include <math.h>
#include <string.h>

static const vyra_rgb_t s_palettes[10][4] = {
    {{168, 85, 247}, {34, 211, 238}, {245, 245, 250}, {124, 58, 237}}, /* 0: purple_cyan */
    {{255, 0, 128},  {0, 245, 255},  {168, 85, 247},  {255, 215, 0}},  /* 1: cyberpunk */
    {{34, 211, 238}, {59, 130, 246}, {139, 92, 246},  {236, 72, 153}}, /* 2: electronic */
    {{57, 255, 20},  {0, 255, 255},  {255, 20, 147},  {255, 255, 0}},  /* 3: neon */
    {{255, 190, 90}, {245, 245, 250}, {168, 85, 247}, {56, 189, 248}}, /* 4: concert */
    {{14, 165, 233}, {34, 211, 238}, {20, 184, 166},  {99, 102, 241}}, /* 5: ocean */
    {{251, 146, 60}, {244, 63, 94},  {168, 85, 247},  {253, 224, 71}}, /* 6: sunset */
    {{255, 147, 41}, {255, 197, 143},{239, 68, 68},   {250, 204, 21}}, /* 7: warm */
    {{245, 245, 250},{148, 163, 184},{34, 211, 238},  {168, 85, 247}}, /* 8: minimal */
    {{34, 197, 94},  {168, 85, 247}, {16, 185, 129},  {192, 132, 252}} /* 9: green_purple */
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
    uint8_t idx = pal_idx % 10U;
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
    ch->static_color = (vyra_rgb_t){168, 85, 247};
    ch->anim_pattern = 255;
    ch->anim_speed = 50;
    ch->anim_audio_react = true;
    ch->pattern_hold_sec = 10;
    ch->pat_blend = 1.0f;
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
    float spd = (ch->mode == VYRA_MODE_ANIMATED) ? (0.25f + ((float)ch->anim_speed / 100.0f) * 1.5f) : (0.5f + ch->latest_energy * 1.2f);
    ch->ambient_phase = fmodf(ch->ambient_phase + dt_ms * 0.0004f * spd, 1000.0f);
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
        ch->latest_energy += (e - ch->latest_energy) * 0.35f;
        ch->latest_bass += (b - ch->latest_bass) * 0.45f;
        if (feat->beat_detected && !feat->stereo.is_silent) {
            ch->beat_flash = 1.0f;
        } else {
            ch->beat_flash = fmaxf(0.0f, ch->beat_flash - dt_ms * 0.006f);
        }
        if (ch->mode == VYRA_MODE_ANIMATED) {
            if (ch->anim_pattern == 255) {
                float hold = (ch->pattern_hold_sec >= 3) ? (float)ch->pattern_hold_sec : 10.0f;
                ch->pat_elapsed_s += dt_s;
                if (ch->pat_elapsed_s >= hold) {
                    ch->pat_elapsed_s = 0.0f;
                    ch->prev_anim_pat = ch->auto_pat_idx;
                    ch->auto_pat_idx = (uint8_t)((ch->auto_pat_idx + 1U) % 23U);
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
                if (outputs[o].is_star) {
                    if (o >= 1 && o <= 5) {
                        uint8_t active_arm = (uint8_t)((uint32_t)(ch->ambient_phase * 10.0f) % 5U);
                        if ((o - 1) == active_arm) {
                            spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f,
                                          sample_palette(ch->palette_idx, ch->ambient_phase), 0.55f,
                                          0.0f, 1000.0f, VYRA_PATTERN_STATIC, 0.0f);
                        }
                    } else {
                        uint8_t arm = (uint8_t)((uint32_t)(ch->ambient_phase * 10.0f) % 5U);
                        spawn_cluster(ch, outputs[o].output_id, 0.10f + 0.20f * (float)arm, 0.18f,
                                      sample_palette(ch->palette_idx, ch->ambient_phase), 0.55f,
                                      0.18f, 1200.0f, VYRA_PATTERN_PING_PONG, 0.0f);
                    }
                } else {
                    spawn_cluster(ch, outputs[o].output_id, 0.2f + 0.6f * ch->ambient_phase, 0.22f,
                                  sample_palette(ch->palette_idx, ch->ambient_phase), 0.55f,
                                  (o % 2 == 0) ? 0.06f : -0.06f, 2400.0f, VYRA_PATTERN_PING_PONG, 0.0f);
                }
            }
        }
        return;
    }
    if (ch->mode == VYRA_MODE_STATIC) {
        return;
    }
    if (state == VYRA_STATE_SILENCE || feat->stereo.is_silent) {
        ch->latest_energy = 0.0f;
        ch->latest_bass = 0.0f;
        ch->beat_flash = 0.0f;
        for (int i = 0; i < VYRA_CLUSTER_POOL_SIZE; ++i) {
            if (ch->pool[i].active) {
                ch->pool[i].lifetime_ms = fminf(ch->pool[i].lifetime_ms, ch->pool[i].age_ms + 35.0f);
            }
        }
        return;
    }

    bool trig = feat->beat_detected || feat->onset_detected || feat->stereo.left_onset || feat->stereo.right_onset;
    if (!trig && !( (state == VYRA_STATE_HIGH_ENERGY || state == VYRA_STATE_DROP) &&
                    feat->combined_energy > 0.15f && vyra_choreo_active_count(ch) == 0 )) {
        return;
    }
    if (ch->spawn_cooldown_ms > 0.0f && !feat->beat_detected) return;

    if (ch->auto_palette) {
        if (state == VYRA_STATE_CALM) ch->palette_idx = 5;
        else if (state == VYRA_STATE_BASS_DOMINANT) ch->palette_idx = 6;
        else if (state == VYRA_STATE_PERCUSSION_DOMINANT) ch->palette_idx = 3;
        else if (state == VYRA_STATE_HIGH_ENERGY || state == VYRA_STATE_DROP) ch->palette_idx = 1;
        else ch->palette_idx = 0;
    }

    ch->spawn_cooldown_ms = ch->reduced_flashing ? 95.0f : 42.0f;
    ch->color_cursor = fmodf(ch->color_cursor + (feat->beat_detected ? 0.25f : 0.14f), 1.0f);
    vyra_rgb_t c_pri = sample_palette(ch->palette_idx, ch->color_cursor);
    vyra_rgb_t c_sec = sample_palette(ch->palette_idx, ch->color_cursor + 0.35f);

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
    if (ch->mode == VYRA_MODE_AUTOMATIC) {
        float hold = (ch->pattern_hold_sec >= 3) ? (float)ch->pattern_hold_sec : 10.0f;
        ch->pat_elapsed_s += dt_s;
        if (ch->pat_elapsed_s >= hold) {
            ch->pat_elapsed_s = 0.0f;
            ch->prev_anim_pat = ch->auto_wled_pat;
            ch->auto_pat_idx = (uint8_t)((ch->auto_pat_idx + 1U) % 23U);
            ch->auto_wled_pat = ch->auto_pat_idx;
            ch->auto_wled_active = ((ch->auto_pat_idx % 2U) == 1U);
            ch->pat_blend = 0.0f;
        }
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
        float bright = fminf(1.0f, (feat->beat_detected ? 0.55f : 0.35f) + band_energy * ch->intensity * 1.45f);

        if (outputs[o].is_star) {
            if (o >= 1 && o <= 5) {
                /* 5-Pin Star aligned with D5 upside-down U (Left -> Top -> Right) */
                int arm_idx = (int)(o - 1);
                if (state == VYRA_STATE_DROP || (feat->beat_detected && feat->sub_bass > 0.30f)) {
                    spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f, col, bright, 0.0f,
                                  145.0f, VYRA_PATTERN_STATIC, bal);
                } else if (phase == 0U) {
                    /* Match D5 Left / Center / Right section */
                    uint8_t sec = (uint8_t)(s_step_idx % 3U);
                    bool match = (sec == 0U && arm_idx <= 1) || (sec == 1U && arm_idx == 2) || (sec == 2U && arm_idx >= 3);
                    if (match) {
                        spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f, col, bright, 0.0f,
                                      165.0f, VYRA_PATTERN_STATIC, bal);
                    }
                } else if (phase == 1U || ch->mode == VYRA_MODE_RAVE) {
                    /* Comet flows in same Left->Right or Right->Left direction as D5 */
                    bool from_left = (s_step_idx % 2U == 0U);
                    int target_arm = from_left ? (int)(s_step_idx % 5U) : (4 - (int)(s_step_idx % 5U));
                    if (arm_idx == target_arm) {
                        spawn_cluster(ch, outputs[o].output_id, from_left ? 0.10f : 0.90f, 0.40f, col, bright,
                                      from_left ? 2.2f : -2.2f, 200.0f, VYRA_PATTERN_LINEAR, bal);
                    }
                } else if (phase == 2U) {
                    /* Symmetrical twin arms matching D5 twin bars */
                    if (arm_idx == 0 || arm_idx == 4) {
                        spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f,
                                      (arm_idx == 0) ? c_pri : c_sec, bright, 0.0f,
                                      175.0f, VYRA_PATTERN_STATIC, (arm_idx == 0) ? -0.5f : 0.5f);
                    }
                } else {
                    /* Alternating Left vs Right halves matching D5 */
                    bool left_half = (s_step_idx % 2U == 0U);
                    if ((left_half && arm_idx <= 1) || (!left_half && arm_idx >= 3) || arm_idx == 2) {
                        spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f, col, bright, 0.0f,
                                      165.0f, VYRA_PATTERN_STATIC, bal);
                    }
                }
                continue;
            }
            float arm_pos[5], arm_w[5];
            uint32_t total_arm_px = 0;
            for (int a = 0; a < 5; ++a) total_arm_px += outputs[o].star_arms[a];
            if (total_arm_px == 0U) total_arm_px = 5U;
            uint32_t cum = 0;
            for (int a = 0; a < 5; ++a) {
                uint32_t len = (outputs[o].star_arms[a] > 0) ? outputs[o].star_arms[a] : 1U;
                arm_w[a] = (float)len / (float)total_arm_px;
                arm_pos[a] = ((float)cum + (float)len * 0.5f) / (float)total_arm_px;
                cum += len;
            }
            if (state == VYRA_STATE_DROP || (feat->beat_detected && feat->sub_bass > 0.30f)) {
                /* Starburst: all 5 arms flash together on heavy drop */
                spawn_cluster(ch, outputs[o].output_id, 0.50f, 1.0f, col, bright, 0.0f,
                              145.0f, VYRA_PATTERN_STATIC, bal);
            } else if (phase == 1U || ch->mode == VYRA_MODE_RAVE) {
                /* 5-Arm Spin / Chase around the star perimeter */
                bool fwd = ((s_step_idx / 8U) % 2U == 0U);
                spawn_cluster(ch, outputs[o].output_id, fwd ? 0.05f : 0.95f, arm_w[0] * 0.85f,
                              col, bright, fwd ? 1.85f : -1.85f, 220.0f, VYRA_PATTERN_LINEAR, bal);
            } else if (phase == 3U) {
                /* Alternating star points (0,2,4 vs 1,3) */
                uint8_t odd = (uint8_t)(s_step_idx % 2U);
                for (int a = 0; a < 5; ++a) {
                    if ((a % 2) == odd) {
                        spawn_cluster(ch, outputs[o].output_id, arm_pos[a], arm_w[a] * 0.92f,
                                      (a % 2 == 0) ? c_pri : c_sec, bright, 0.0f,
                                      155.0f, VYRA_PATTERN_STATIC, bal);
                    }
                }
            } else {
                /* Twin opposite star arms popping on beats */
                int a1 = (int)(s_step_idx % 5U);
                int a2 = (a1 + 2) % 5;
                spawn_cluster(ch, outputs[o].output_id, arm_pos[a1], arm_w[a1] * 0.92f,
                              c_pri, bright, 0.0f, 155.0f, VYRA_PATTERN_STATIC, bal);
                spawn_cluster(ch, outputs[o].output_id, arm_pos[a2], arm_w[a2] * 0.92f,
                              c_sec, bright, 0.0f, 155.0f, VYRA_PATTERN_STATIC, bal);
            }
            continue;
        }

        if (outputs[o].freq_zone == VYRA_FREQ_BASS || ch->mode == VYRA_MODE_BASS) {
            /* Punchy bass/backlight flash: full or alternating wide bars with fast snap-off */
            float pos = (feat->sub_bass > 0.28f || state == VYRA_STATE_DROP) ? 0.50f
                        : ((s_step_idx % 2U == 0U) ? 0.25f : 0.75f);
            float w = (pos == 0.50f) ? 1.0f : (0.34f + 0.22f * band_energy);
            spawn_cluster(ch, outputs[o].output_id, pos, w, col, bright, 0.0f,
                          145.0f, VYRA_PATTERN_STATIC, bal);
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
        } else if (ch->mode == VYRA_MODE_RAVE || state == VYRA_STATE_DROP) {
            /* Drop / Rave: alternating Left / Center / Right punchy sections + full beat hit */
            uint8_t sec = (uint8_t)(s_step_idx % 3U);
            float pos = (sec == 0U) ? 0.17f : ((sec == 1U) ? 0.50f : 0.83f);
            float w = (feat->beat_detected && feat->sub_bass > 0.30f) ? 0.96f : 0.28f;
            if (w > 0.9f) pos = 0.50f;
            spawn_cluster(ch, outputs[o].output_id, pos, w, col, bright, 0.0f,
                          145.0f, VYRA_PATTERN_STATIC, bal);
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
                                  uint8_t output_id, bool is_star_arm, int arm_idx, float arm_off,
                                  float inten, bool audio_live, float audio_mul, const vyra_choreo_t *ch) {
    float v = 0.0f;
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
                case 14: { /* Alternating Sections / Odd-Even Star Arms */
                    int step = (int)(t * 2.0f) % 2;
                    if (is_star_arm) {
                        v = ((arm_idx % 2) == step) ? 0.95f : 0.0f;
                    } else {
                        int seg = (int)(u * 4.0f);
                        v = ((seg % 2) == step) ? 0.95f : 0.0f;
                    }
                    c = sample_palette(pal, (float)step * 0.5f + arm_off);
                    break;
                }
                case 15: { /* Warm Festive Glow */
                    float sh = 0.55f + 0.45f * sinf(t * 4.0f + u * 6.28f + (float)arm_idx * 1.3f);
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
                case 22:
                default: { /* Dissolve / Sparkle Fade */
                    uint32_t h = (uint32_t)(idx * 2246822519U) ^ (uint32_t)(output_id * 3266489917U);
                    uint32_t tick = (uint32_t)(t * 16.0f + (float)(h & 0xFFU));
                    uint32_t r = ((h ^ (tick * 668265263U)) >> 16) & 0xFFU;
                    v = (r > (uint32_t)(210 - 60 * inten)) ? ((float)(r - 120) / 135.0f) : 0.0f;
                    c = sample_palette(pal, (float)(h & 0xFFU) / 255.0f + t * 0.1f);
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

    if (ch->mode == VYRA_MODE_ANIMATED ||
        (ch->mode == VYRA_MODE_AUTOMATIC && ch->auto_wled_active && out->freq_zone == VYRA_FREQ_ALL && ch->latest_energy > 0.02f)) {
        float t = ch->ambient_phase;
        uint8_t pal = ch->auto_palette ? 0 : ch->palette_idx;
        bool is_star_arm = (out->is_star && out->output_id >= 1 && out->output_id <= 5);
        int arm_idx = is_star_arm ? (int)(out->output_id - 1) : 0;
        float arm_off = is_star_arm ? ((float)arm_idx * 0.20f) : 0.0f;
        float inten = fmaxf(0.25f, fminf(1.60f, ch->intensity));
        bool audio_live = (ch->mode == VYRA_MODE_AUTOMATIC) || (ch->anim_audio_react && (ch->latest_energy > 0.02f || ch->beat_flash > 0.02f));
        float audio_mul = audio_live ? fminf(1.25f, 0.25f + ch->latest_energy * 1.15f + ch->beat_flash * 0.50f) : 1.0f;
        uint8_t active_pat = (ch->mode == VYRA_MODE_AUTOMATIC)
                             ? ch->auto_wled_pat
                             : ((ch->anim_pattern == 255) ? ch->auto_pat_idx : ch->anim_pattern);
        float blend = ch->pat_blend;

        for (uint16_t i = 0; i < n; ++i) {
            uint16_t idx = out->reversed ? (uint16_t)(n - 1U - i) : i;
            float u = (n > 1U) ? ((float)idx / (float)(n - 1U)) : 0.5f;
            if (is_star_arm) {
                /* Map each Star Arm (0..4) onto the D5 upside-down U (0.0..1.0) so waves & comets connect seamlessly */
                static const float k_star_u[5] = { 0.12f, 0.32f, 0.50f, 0.68f, 0.88f };
                u = k_star_u[arm_idx] + (u - 0.5f) * 0.18f;
                arm_off = 0.0f;
            }
            vyra_rgb_t c = eval_wled_pixel(active_pat, u, idx, t, pal, out->output_id, is_star_arm, arm_idx, arm_off, inten, audio_live, audio_mul, ch);
            if (blend < 0.999f) {
                vyra_rgb_t cp = eval_wled_pixel(ch->prev_anim_pat, u, idx, t, pal, out->output_id, is_star_arm, arm_idx, arm_off, inten, audio_live, audio_mul, ch);
                float ib = 1.0f - blend;
                c.r = (uint8_t)(cp.r * ib + c.r * blend);
                c.g = (uint8_t)(cp.g * ib + c.g * blend);
                c.b = (uint8_t)(cp.b * ib + c.b * blend);
            }
            pixel_buf[i].r = (uint8_t)(c.r * out_scale);
            pixel_buf[i].g = (uint8_t)(c.g * out_scale);
            pixel_buf[i].b = (uint8_t)(c.b * out_scale);
        }
        return;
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
