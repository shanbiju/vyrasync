#ifndef VYRA_BOARD_DIAG_H
#define VYRA_BOARD_DIAG_H

#include "vyra_types.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char chip_model[24];
    uint8_t revision;
    uint8_t cores;
    uint32_t flash_size_bytes;
    uint32_t psram_size_bytes;
} vyra_board_info_t;

void vyra_diag_collect_board_info(vyra_board_info_t *info);
void vyra_diag_print_boot_banner(const vyra_board_info_t *info);
int vyra_diag_format_telemetry_json(char *buf, size_t cap, const vyra_audio_features_t *feat,
                                    vyra_music_state_t state, uint8_t active_clusters, float fps);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_BOARD_DIAG_H */
