#include "audio/pcm_buffer.h"
#include <string.h>

#define RING_MASK (VYRA_PCM_RING_FRAMES - 1U)

void vyra_pcm_ring_init(vyra_pcm_ring_t *ring, uint32_t sample_rate_hz) {
    memset(ring, 0, sizeof(*ring));
    ring->sample_rate_hz = sample_rate_hz ? sample_rate_hz : 44100U;
}

size_t vyra_pcm_ring_available(const vyra_pcm_ring_t *ring) {
    return (ring->write_idx - ring->read_idx) & RING_MASK;
}

size_t vyra_pcm_ring_push(vyra_pcm_ring_t *ring, const int16_t *interleaved_lr, size_t num_frames) {
    size_t pushed = 0;
    size_t w = ring->write_idx;
    size_t r = ring->read_idx;
    for (size_t i = 0; i < num_frames; ++i) {
        size_t next_w = (w + 1U) & RING_MASK;
        if (next_w == r) {
            /* Advance read pointer on overflow to keep newest real-time audio */
            r = (r + 1U) & RING_MASK;
        }
        ring->samples[w * 2U] = interleaved_lr[i * 2U];
        ring->samples[w * 2U + 1U] = interleaved_lr[i * 2U + 1U];
        w = next_w;
        pushed++;
    }
    ring->read_idx = r;
    ring->write_idx = w;
    return pushed;
}

size_t vyra_pcm_ring_pop(vyra_pcm_ring_t *ring, int16_t *out_left, int16_t *out_right, size_t max_frames) {
    size_t count = 0;
    size_t r = ring->read_idx;
    size_t w = ring->write_idx;
    while (r != w && count < max_frames) {
        out_left[count] = ring->samples[r * 2U];
        out_right[count] = ring->samples[r * 2U + 1U];
        r = (r + 1U) & RING_MASK;
        count++;
    }
    ring->read_idx = r;
    return count;
}
