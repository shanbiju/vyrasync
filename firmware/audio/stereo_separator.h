#ifndef VYRA_STEREO_SEPARATOR_H
#define VYRA_STEREO_SEPARATOR_H

#include "vyra_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float noise_gate;
    float smoothing;
    float prev_balance;
    float prev_left_rms;
    float prev_right_rms;
} vyra_stereo_state_t;

void vyra_stereo_init(vyra_stereo_state_t *st, float noise_gate, float smoothing);
void vyra_stereo_analyze(vyra_stereo_state_t *st, const int16_t *left, const int16_t *right,
                         size_t num_frames, float *out_l_f, float *out_r_f,
                         vyra_stereo_analysis_t *out_stereo);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_STEREO_SEPARATOR_H */
