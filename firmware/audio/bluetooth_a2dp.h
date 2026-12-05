#ifndef VYRA_BLUETOOTH_A2DP_H
#define VYRA_BLUETOOTH_A2DP_H

#include "audio/pcm_buffer.h"
#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t vyra_bt_a2dp_init(const char *device_name, vyra_pcm_ring_t *ring);
bool vyra_bt_is_connected(void);
bool vyra_bt_is_streaming(void);
uint32_t vyra_bt_get_sample_rate(void);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_BLUETOOTH_A2DP_H */
