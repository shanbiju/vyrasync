#include "audio/stereo_separator.h"
#include <math.h>

void vyra_stereo_init(vyra_stereo_state_t *st, float noise_gate, float smoothing) {
    st->noise_gate = noise_gate;
    st->smoothing = smoothing;
    st->prev_balance = 0.0f;
    st->prev_left_rms = 0.0f;
    st->prev_right_rms = 0.0f;
}

void vyra_stereo_analyze(vyra_stereo_state_t *st, const int16_t *left, const int16_t *right,
                         size_t num_frames, float *out_l_f, float *out_r_f,
                         vyra_stereo_analysis_t *out_stereo) {
    if (num_frames == 0) {
        return;
    }

    float sum_l = 0.0f, sum_r = 0.0f;
    const float inv_32768 = 1.0f / 32768.0f;
    for (size_t i = 0; i < num_frames; ++i) {
        float lf = (float)left[i] * inv_32768;
        float rf = (float)right[i] * inv_32768;
        out_l_f[i] = lf;
        out_r_f[i] = rf;
        sum_l += lf;
        sum_r += rf;
    }

    float mean_l = sum_l / (float)num_frames;
    float mean_r = sum_r / (float)num_frames;
    float sq_l = 0.0f, sq_r = 0.0f;
    float pk_l = 0.0f, pk_r = 0.0f;

    for (size_t i = 0; i < num_frames; ++i) {
        float l = out_l_f[i] - mean_l;
        float r = out_r_f[i] - mean_r;
        out_l_f[i] = l;
        out_r_f[i] = r;
        sq_l += l * l;
        sq_r += r * r;
        float al = fabsf(l);
        float ar = fabsf(r);
        if (al > pk_l) pk_l = al;
        if (ar > pk_r) pk_r = ar;
    }

    float l_rms = sqrtf(sq_l / (float)num_frames);
    float r_rms = sqrtf(sq_r / (float)num_frames);
    float max_rms = (l_rms > r_rms) ? l_rms : r_rms;
    bool silent = max_rms < st->noise_gate;

    float lg = silent ? 0.0f : fmaxf(0.0f, l_rms - st->noise_gate * 0.5f);
    float rg = silent ? 0.0f : fmaxf(0.0f, r_rms - st->noise_gate * 0.5f);
    float raw_bal = silent ? 0.0f : ((rg - lg) / (rg + lg + 1e-6f));

    float bal = st->smoothing * st->prev_balance + (1.0f - st->smoothing) * raw_bal;
    if (silent && fabsf(bal) < 0.02f) {
        bal = 0.0f;
    }

    out_stereo->left_rms = lg;
    out_stereo->right_rms = rg;
    out_stereo->left_peak = pk_l;
    out_stereo->right_peak = pk_r;
    out_stereo->balance = bal;
    out_stereo->pan_velocity = (bal - st->prev_balance) * 43.0f;
    out_stereo->left_onset = (!silent) && (lg > st->prev_left_rms * 1.45f + 0.02f);
    out_stereo->right_onset = (!silent) && (rg > st->prev_right_rms * 1.45f + 0.02f);
    out_stereo->is_silent = silent;

    st->prev_balance = bal;
    st->prev_left_rms = 0.7f * st->prev_left_rms + 0.3f * lg;
    st->prev_right_rms = 0.7f * st->prev_right_rms + 0.3f * rg;
}
