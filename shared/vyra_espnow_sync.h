#ifndef VYRA_ESPNOW_SYNC_H
#define VYRA_ESPNOW_SYNC_H

#include <stdint.h>

#define VYRA_ESPNOW_MAGIC 0x56595253UL /* 'VYRS' */

typedef struct __attribute__((packed)) {
    uint32_t magic;       /* VYRA_ESPNOW_MAGIC */
    uint8_t  music_state; /* vyra_music_state_t */
    uint8_t  beat_style;  /* 0..99 */
    uint8_t  beat_hit;    /* 1 on beat/onset, 0 on keepalive */
    uint8_t  sudden_drop; /* 1 when pattern/drop changes */
    uint8_t  sub_bass;    /* 0..255 */
    uint8_t  energy;      /* 0..255 */
    uint8_t  bpm;         /* 60..200 */
    uint8_t  palette_idx; /* 0..29 */
} vyra_espnow_sync_t;

#endif /* VYRA_ESPNOW_SYNC_H */
