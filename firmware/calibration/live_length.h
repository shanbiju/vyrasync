#ifndef VYRA_LIVE_LENGTH_H
#define VYRA_LIVE_LENGTH_H

#include "vyra_types.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool active;
    uint8_t output_id;
    uint16_t target_pixels;
    uint16_t previous_pixels;
    bool endpoint_marker;
    vyra_rgb_t test_color;
    uint8_t test_brightness;
    uint32_t last_update_ms;
} vyra_calibration_t;

void vyra_cal_init(vyra_calibration_t *cal);
void vyra_cal_start(vyra_calibration_t *cal, const vyra_output_config_t *out);
void vyra_cal_set_length(vyra_calibration_t *cal, uint16_t pixels, bool endpoint_marker, uint32_t now_ms);
void vyra_cal_set_color(vyra_calibration_t *cal, uint8_t r, uint8_t g, uint8_t b);
uint16_t vyra_cal_render(const vyra_calibration_t *cal, vyra_rgb_t *buf, uint16_t buf_cap);
void vyra_cal_save(vyra_calibration_t *cal, vyra_output_config_t *out);
void vyra_cal_cancel(vyra_calibration_t *cal, vyra_output_config_t *out);

#ifdef __cplusplus
}
#endif

#endif /* VYRA_LIVE_LENGTH_H */
