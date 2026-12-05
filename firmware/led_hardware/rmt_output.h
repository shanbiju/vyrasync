#ifndef VYRA_RMT_OUTPUT_H
#define VYRA_RMT_OUTPUT_H

#include "esp_err.h"
#include "vyra_types.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t vyra_led_hw_init(const vyra_output_config_t *outputs, uint8_t count);
esp_err_t vyra_led_hw_show(uint8_t output_id, const vyra_rgb_t *pixels, uint16_t count,
                           vyra_color_order_t order, uint8_t global_brightness, uint16_t max_current_ma);
uint32_t vyra_led_estimate_current_ma(const vyra_rgb_t *pixels, uint16_t count);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_RMT_OUTPUT_H */
