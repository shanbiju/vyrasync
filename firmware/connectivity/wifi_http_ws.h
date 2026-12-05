#ifndef VYRA_WIFI_HTTP_WS_H
#define VYRA_WIFI_HTTP_WS_H

#include "calibration/live_length.h"
#include "choreography/cluster_engine.h"
#include "configuration/nvs_config.h"
#include "diagnostics/board_diag.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    vyra_config_t *config;
    vyra_choreo_t *choreo;
    vyra_calibration_t *cal;
    const vyra_board_info_t *board;
    const vyra_audio_features_t *latest_feat;
    const vyra_music_state_t *latest_state;
} vyra_net_ctx_t;

esp_err_t vyra_net_start(vyra_net_ctx_t *ctx);
bool vyra_net_has_ws_clients(void);
void vyra_net_broadcast_ws(const char *json_text, size_t len);
void vyra_net_handle_command_json(const char *txt);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_WIFI_HTTP_WS_H */
