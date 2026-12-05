#include "intelligence/music_state.h"
#include <string.h>

void vyra_intel_init(vyra_music_intel_t *intel) {
    memset(intel, 0, sizeof(*intel));
    intel->state = VYRA_STATE_SILENCE;
}

vyra_music_state_t vyra_intel_update(vyra_music_intel_t *intel, const vyra_audio_features_t *feat) {
    uint32_t ts = feat->timestamp_ms;
    float e = feat->combined_energy;

    intel->short_energy[intel->short_idx] = e;
    intel->short_idx = (intel->short_idx + 1U) & 15U;
    intel->long_energy[intel->long_idx] = e;
    intel->long_idx = (intel->long_idx + 1U) & 127U;
    intel->onset_mask = (intel->onset_mask << 1U) | (feat->onset_detected ? 1U : 0U);

    if (feat->stereo.is_silent && e < 0.02f) {
        if (ts - intel->state_entered_ms >= 350U || intel->state == VYRA_STATE_SILENCE) {
            if (intel->state != VYRA_STATE_SILENCE) {
                intel->state = VYRA_STATE_SILENCE;
                intel->state_entered_ms = ts;
            }
        }
        return intel->state;
    }

    float short_avg = 0.0f, long_avg = 0.0f;
    for (int i = 0; i < 16; ++i) short_avg += intel->short_energy[i];
    short_avg /= 16.0f;
    for (int i = 0; i < 128; ++i) long_avg += intel->long_energy[i];
    long_avg /= 128.0f;

    float bass_t = 0.5f * (feat->sub_bass + feat->bass);
    float mid_t = 0.5f * (feat->low_mid + feat->mid);
    float high_t = (feat->upper_mid + feat->presence + feat->treble) / 3.0f;
    float max_mh = (mid_t > high_t) ? mid_t : high_t;

    int onset_count = __builtin_popcount(intel->onset_mask);
    vyra_music_state_t cand = intel->state;

    if (long_avg > 0.12f && short_avg > long_avg * 1.55f && bass_t > 0.45f && feat->beat_detected) {
        cand = VYRA_STATE_DROP;
    } else if (long_avg > 0.25f && short_avg < long_avg * 0.45f && short_avg > 0.05f) {
        cand = VYRA_STATE_BREAKDOWN;
    } else if (bass_t > max_mh * 1.45f && bass_t > 0.30f) {
        cand = VYRA_STATE_BASS_DOMINANT;
    } else if (onset_count >= 7 && high_t > 0.22f) {
        cand = VYRA_STATE_PERCUSSION_DOMINANT;
    } else if (mid_t > bass_t * 1.25f && mid_t > 0.22f) {
        cand = VYRA_STATE_MELODY_DOMINANT;
    } else if (short_avg < 0.12f) {
        cand = VYRA_STATE_CALM;
    } else if (short_avg < 0.28f) {
        cand = VYRA_STATE_LOW_ENERGY;
    } else if (short_avg < 0.55f) {
        cand = VYRA_STATE_MEDIUM_ENERGY;
    } else {
        cand = VYRA_STATE_HIGH_ENERGY;
    }

    if (cand != intel->state) {
        uint32_t hold = (cand == VYRA_STATE_DROP || cand == VYRA_STATE_BREAKDOWN) ? 180U : 500U;
        if (ts - intel->state_entered_ms >= hold) {
            intel->state = cand;
            intel->state_entered_ms = ts;
        }
    }
    return intel->state;
}

const char *vyra_music_state_name(vyra_music_state_t state) {
    switch (state) {
        case VYRA_STATE_SILENCE: return "SILENCE";
        case VYRA_STATE_CALM: return "CALM";
        case VYRA_STATE_LOW_ENERGY: return "LOW_ENERGY";
        case VYRA_STATE_MEDIUM_ENERGY: return "MEDIUM_ENERGY";
        case VYRA_STATE_HIGH_ENERGY: return "HIGH_ENERGY";
        case VYRA_STATE_BASS_DOMINANT: return "BASS_DOMINANT";
        case VYRA_STATE_MELODY_DOMINANT: return "MELODY_DOMINANT";
        case VYRA_STATE_PERCUSSION_DOMINANT: return "PERCUSSION_DOMINANT";
        case VYRA_STATE_BUILDUP: return "BUILDUP";
        case VYRA_STATE_DROP: return "DROP";
        case VYRA_STATE_BREAKDOWN: return "BREAKDOWN";
        default: return "UNKNOWN";
    }
}
