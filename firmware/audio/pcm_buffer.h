#ifndef VYRA_PCM_BUFFER_H
#define VYRA_PCM_BUFFER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Preallocated stereo int16 ring buffer (power-of-two capacity in stereo frames) */
#define VYRA_PCM_RING_FRAMES 2048

typedef struct {
    int16_t samples[VYRA_PCM_RING_FRAMES * 2];
    volatile size_t write_idx;
    volatile size_t read_idx;
    volatile uint32_t sample_rate_hz;
} vyra_pcm_ring_t;

void vyra_pcm_ring_init(vyra_pcm_ring_t *ring, uint32_t sample_rate_hz);
size_t vyra_pcm_ring_push(vyra_pcm_ring_t *ring, const int16_t *interleaved_lr, size_t num_frames);
size_t vyra_pcm_ring_pop(vyra_pcm_ring_t *ring, int16_t *out_left, int16_t *out_right, size_t max_frames);
size_t vyra_pcm_ring_available(const vyra_pcm_ring_t *ring);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_PCM_BUFFER_H */
