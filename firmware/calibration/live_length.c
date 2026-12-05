#include "calibration/live_length.h"
#include <string.h>

void vyra_cal_init(vyra_calibration_t *cal) {
    memset(cal, 0, sizeof(*cal));
    cal->endpoint_marker = true;
    cal->test_color = (vyra_rgb_t){34, 197, 94};
    cal->test_brightness = 96;
}

void vyra_cal_start(vyra_calibration_t *cal, const vyra_output_config_t *out) {
    cal->active = true;
    cal->output_id = out->output_id;
    cal->target_pixels = out->pixel_count;
    cal->previous_pixels = out->pixel_count;
    cal->endpoint_marker = true;
    cal->test_color = (vyra_rgb_t){34, 197, 94};
    cal->test_brightness = 96;
}

void vyra_cal_set_length(vyra_calibration_t *cal, uint16_t pixels, bool endpoint_marker, uint32_t now_ms) {
    if (pixels < 1) pixels = 1;
    if (pixels > VYRA_MAX_PIXELS_PER_OUT) pixels = VYRA_MAX_PIXELS_PER_OUT;
    cal->target_pixels = pixels;
    cal->endpoint_marker = endpoint_marker;
    cal->last_update_ms = now_ms;
}

void vyra_cal_set_color(vyra_calibration_t *cal, uint8_t r, uint8_t g, uint8_t b) {
    cal->test_color = (vyra_rgb_t){r, g, b};
}

uint16_t vyra_cal_render(const vyra_calibration_t *cal, vyra_rgb_t *buf, uint16_t buf_cap) {
    /* Clear up to previous_pixels or target_pixels so decreasing slider turns off excess LEDs */
    uint16_t clear_count = cal->previous_pixels > cal->target_pixels ? cal->previous_pixels : cal->target_pixels;
    if (clear_count < 300U) clear_count = 300U;
    if (clear_count > buf_cap) clear_count = buf_cap;

    memset(buf, 0, clear_count * sizeof(vyra_rgb_t));

    float scale = (float)cal->test_brightness / 255.0f;
    uint16_t lit = cal->target_pixels < clear_count ? cal->target_pixels : clear_count;
    for (uint16_t i = 0; i < lit; ++i) {
        buf[i].r = (uint8_t)(cal->test_color.r * scale);
        buf[i].g = (uint8_t)(cal->test_color.g * scale);
        buf[i].b = (uint8_t)(cal->test_color.b * scale);
    }
    if (lit > 0 && cal->endpoint_marker) {
        buf[lit - 1].r = 220;
        buf[lit - 1].g = 20;
        buf[lit - 1].b = 20;
    }
    return clear_count;
}

void vyra_cal_save(vyra_calibration_t *cal, vyra_output_config_t *out) {
    out->pixel_count = cal->target_pixels;
    cal->active = false;
}

void vyra_cal_cancel(vyra_calibration_t *cal, vyra_output_config_t *out) {
    out->pixel_count = cal->previous_pixels;
    cal->active = false;
}
