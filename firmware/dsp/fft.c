#include "dsp/fft.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void radix2_fft(float *real, float *imag, size_t n) {
    size_t j = 0;
    for (size_t i = 0; i < n; ++i) {
        if (i < j) {
            float tr = real[i]; real[i] = real[j]; real[j] = tr;
            float ti = imag[i]; imag[i] = imag[j]; imag[j] = ti;
        }
        size_t m = n >> 1;
        while (m >= 1 && j >= m) {
            j -= m;
            m >>= 1;
        }
        j += m;
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        float ang = -2.0f * (float)M_PI / (float)len;
        float wlen_r = cosf(ang);
        float wlen_i = sinf(ang);
        for (size_t i = 0; i < n; i += len) {
            float wr = 1.0f, wi = 0.0f;
            for (size_t k = 0; k < len / 2; ++k) {
                size_t u_idx = i + k;
                size_t v_idx = i + k + len / 2;
                float vr = real[v_idx] * wr - imag[v_idx] * wi;
                float vi = real[v_idx] * wi + imag[v_idx] * wr;
                real[v_idx] = real[u_idx] - vr;
                imag[v_idx] = imag[u_idx] - vi;
                real[u_idx] += vr;
                imag[u_idx] += vi;
                float next_wr = wr * wlen_r - wi * wlen_i;
                wi = wr * wlen_i + wi * wlen_r;
                wr = next_wr;
            }
        }
    }
}

static void compute_mag(vyra_dsp_t *dsp, const float *ring, float *out_mag) {
    for (size_t i = 0; i < VYRA_FFT_SIZE; ++i) {
        dsp->real[i] = ring[i] * dsp->window[i];
        dsp->imag[i] = 0.0f;
    }
    radix2_fft(dsp->real, dsp->imag, VYRA_FFT_SIZE);
    const float norm = 2.0f / (float)VYRA_FFT_SIZE;
    for (size_t b = 0; b <= VYRA_FFT_SIZE / 2; ++b) {
        out_mag[b] = sqrtf(dsp->real[b] * dsp->real[b] + dsp->imag[b] * dsp->imag[b]) * norm;
    }
}

void vyra_dsp_init(vyra_dsp_t *dsp, float sensitivity, bool adaptive_gain) {
    memset(dsp, 0, sizeof(*dsp));
    for (size_t i = 0; i < VYRA_FFT_SIZE; ++i) {
        dsp->window[i] = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * (float)i / (float)(VYRA_FFT_SIZE - 1)));
    }
    dsp->sensitivity = sensitivity;
    dsp->adaptive_gain = adaptive_gain;
    dsp->gain_level = 1.0f;
    dsp->energy_ema = 0.1f;
    dsp->current_bpm = 120.0f;
}

void vyra_dsp_process(vyra_dsp_t *dsp, const float *left_ac, const float *right_ac,
                      size_t num_frames, uint32_t sample_rate_hz, uint32_t ts_ms,
                      const vyra_stereo_analysis_t *stereo, vyra_audio_features_t *out_feat) {
    static const float band_edges[VYRA_NUM_BANDS + 1] = {
        20, 40, 60, 120, 250, 375, 500, 900, 1400, 2000, 2800, 4000, 5000, 6000, 7500, 9000, 11000
    };

    float combined = sqrtf(0.5f * (stereo->left_rms * stereo->left_rms + stereo->right_rms * stereo->right_rms));
    if (dsp->adaptive_gain && !stereo->is_silent) {
        dsp->energy_ema = 0.98f * dsp->energy_ema + 0.02f * combined;
        float target = 0.35f / fmaxf(dsp->energy_ema, 0.04f);
        if (target < 0.4f) target = 0.4f;
        if (target > 4.0f) target = 4.0f;
        dsp->gain_level = 0.92f * dsp->gain_level + 0.08f * target;
    } else if (stereo->is_silent) {
        dsp->gain_level = 0.95f * dsp->gain_level + 0.05f * 1.0f;
    }
    float gain = dsp->gain_level * dsp->sensitivity;

    /* Single combined FFT (non-canceling power/energy) for fast 60 FPS Stage 1 DSP */
    size_t dec_n = num_frames / 2U;
    if (dec_n > VYRA_FFT_SIZE) dec_n = VYRA_FFT_SIZE;
    if (dec_n > 0) {
        memmove(dsp->ring_l, dsp->ring_l + dec_n, (VYRA_FFT_SIZE - dec_n) * sizeof(float));
        for (size_t i = 0; i < dec_n; ++i) {
            size_t idx = i * 2U;
            float l = 0.5f * (left_ac[idx] + left_ac[idx + 1U]);
            float r = 0.5f * (right_ac[idx] + right_ac[idx + 1U]);
            dsp->ring_l[VYRA_FFT_SIZE - dec_n + i] = (fabsf(l) >= fabsf(r)) ? l : r;
        }
    }

    compute_mag(dsp, dsp->ring_l, dsp->mag_l);

    float analysis_sr = (float)(sample_rate_hz >= 40000U ? sample_rate_hz / 2U : sample_rate_hz);
    float bin_hz = analysis_sr / (float)VYRA_FFT_SIZE;

    float flux = 0.0f;
    for (size_t b = 0; b <= VYRA_FFT_SIZE / 2; ++b) {
        float m = dsp->mag_l[b];
        float diff = m - dsp->prev_mag[b];
        if (diff > 0.0f) flux += diff;
        dsp->prev_mag[b] = m;
    }
    flux *= gain;
    dsp->flux_hist[dsp->flux_idx] = flux;
    dsp->flux_idx = (dsp->flux_idx + 1U) & 31U;

    for (size_t band = 0; band < VYRA_NUM_BANDS; ++band) {
        float val = 0.0f;
        if (!stereo->is_silent) {
            size_t b0 = (size_t)(band_edges[band] / bin_hz);
            size_t b1 = (size_t)(band_edges[band + 1] / bin_hz);
            if (b1 <= b0) b1 = b0 + 1;
            if (b1 > VYRA_FFT_SIZE / 2) b1 = VYRA_FFT_SIZE / 2;
            float sq = 0.0f;
            for (size_t b = b0; b <= b1; ++b) {
                float m = dsp->prev_mag[b] * gain * 2.6f;
                sq += m * m;
            }
            val = sqrtf(sq / (float)(b1 - b0 + 1));
            if (val > 1.0f) val = 1.0f;
        }
        float c = (val > dsp->smoothed_bands[band]) ? 0.95f : 0.55f;
        dsp->smoothed_bands[band] = (1.0f - c) * dsp->smoothed_bands[band] + c * val;
        out_feat->bands[band] = dsp->smoothed_bands[band];
    }

    float flux_mean = 0.0f;
    for (size_t i = 0; i < 32; ++i) flux_mean += dsp->flux_hist[i];
    flux_mean /= 32.0f;
    bool onset = (!stereo->is_silent) && (flux > fmaxf(0.04f, flux_mean * 1.22f));

    float bass_avg = 0.25f * (out_feat->bands[0] + out_feat->bands[1] + out_feat->bands[2] + out_feat->bands[3]);
    bool beat = false;
    if (onset && bass_avg > 0.14f && (ts_ms - dsp->last_beat_ms >= 100U)) {
        beat = true;
        uint32_t dt = ts_ms - dsp->last_beat_ms;
        if (dt >= 250U && dt <= 2000U) {
            float inst_bpm = 60000.0f / (float)dt;
            dsp->current_bpm = 0.8f * dsp->current_bpm + 0.2f * inst_bpm;
        }
        dsp->last_beat_ms = ts_ms;
    }

    out_feat->timestamp_ms = ts_ms;
    out_feat->sample_rate_hz = sample_rate_hz;
    out_feat->stereo = *stereo;
    out_feat->combined_energy = fminf(1.0f, combined * gain);
    out_feat->gain_applied = gain;
    out_feat->sub_bass = 0.5f * (out_feat->bands[0] + out_feat->bands[1]);
    out_feat->bass = 0.5f * (out_feat->bands[2] + out_feat->bands[3]);
    out_feat->low_mid = 0.5f * (out_feat->bands[4] + out_feat->bands[5]);
    out_feat->mid = (out_feat->bands[6] + out_feat->bands[7] + out_feat->bands[8]) / 3.0f;
    out_feat->upper_mid = 0.5f * (out_feat->bands[9] + out_feat->bands[10]);
    out_feat->presence = 0.5f * (out_feat->bands[11] + out_feat->bands[12]);
    out_feat->treble = (out_feat->bands[13] + out_feat->bands[14] + out_feat->bands[15]) / 3.0f;
    out_feat->spectral_flux = flux;
    out_feat->onset_detected = onset;
    out_feat->beat_detected = beat;
    out_feat->bpm = stereo->is_silent ? 0.0f : dsp->current_bpm;
}
