#ifndef VYRA_CORE_ESPNOW_SYNC_H
#define VYRA_CORE_ESPNOW_SYNC_H

#include "esp_err.h"
#include "vyra_espnow_sync.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t vyra_espnow_tx_init(void);
void vyra_espnow_tx_send(const vyra_espnow_sync_t *pkt);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_CORE_ESPNOW_SYNC_H */
