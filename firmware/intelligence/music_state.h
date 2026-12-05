#ifndef VYRA_MUSIC_STATE_H
#define VYRA_MUSIC_STATE_H

#include "vyra_types.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    vyra_music_state_t state;
    uint32_t state_entered_ms;
    float short_energy[16];
    float long_energy[128];
    uint8_t short_idx;
    uint8_t long_idx;
    uint32_t onset_mask;
} vyra_music_intel_t;

void vyra_intel_init(vyra_music_intel_t *intel);
vyra_music_state_t vyra_intel_update(vyra_music_intel_t *intel, const vyra_audio_features_t *feat);
const char *vyra_music_state_name(vyra_music_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_MUSIC_STATE_H */
