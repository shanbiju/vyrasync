#ifndef VYRA_DSP_FFT_H
#define VYRA_DSP_FFT_H

#include "vyra_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VYRA_FFT_SIZE 512

typedef struct {
    float window[VYRA_FFT_SIZE];
    float ring_l[VYRA_FFT_SIZE];
    float ring_r[VYRA_FFT_SIZE];
    float real[VYRA_FFT_SIZE];
    float imag[VYRA_FFT_SIZE];
    float mag_l[VYRA_FFT_SIZE / 2 + 1];
    float mag_r[VYRA_FFT_SIZE / 2 + 1];
    float prev_mag[VYRA_FFT_SIZE / 2 + 1];
    float smoothed_bands[VYRA_NUM_BANDS];
    float flux_hist[32];
    uint8_t flux_idx;
    float energy_ema;
    float gain_level;
    float sensitivity;
    bool adaptive_gain;
    uint32_t last_beat_ms;
    float current_bpm;
} vyra_dsp_t;

void vyra_dsp_init(vyra_dsp_t *dsp, float sensitivity, bool adaptive_gain);
void vyra_dsp_process(vyra_dsp_t *dsp, const float *left_ac, const float *right_ac,
                      size_t num_frames, uint32_t sample_rate_hz, uint32_t ts_ms,
                      const vyra_stereo_analysis_t *stereo, vyra_audio_features_t *out_feat);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_DSP_FFT_H */
