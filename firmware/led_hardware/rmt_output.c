#include "led_hardware/rmt_output.h"
#include "driver/rmt_tx.h"
#include "esp_log.h"
#include <math.h>
#include <string.h>

static const char *TAG = "vyra_rmt";

static rmt_channel_handle_t s_chan[VYRA_MAX_OUTPUTS] = {NULL};
static rmt_encoder_handle_t s_enc[VYRA_MAX_OUTPUTS] = {NULL};
/* Internal preallocated wire-order byte buffer (shared across sequential RMT TX calls) */
static uint8_t s_wire_buf[VYRA_MAX_PIXELS_PER_OUT * 3U];
static uint8_t s_gamma_lut[256];
static bool s_gamma_ready = false;

static void build_gamma_lut(void) {
    if (s_gamma_ready) return;
    for (int i = 0; i < 256; ++i) {
        s_gamma_lut[i] = (uint8_t)(powf((float)i / 255.0f, 2.2f) * 255.0f + 0.5f);
    }
    s_gamma_ready = true;
}

static esp_err_t init_channel(uint8_t idx, uint8_t gpio) {
    rmt_tx_channel_config_t tx_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = gpio,
        .mem_block_symbols = 64,
        .resolution_hz = 10000000, /* 10 MHz = 0.1 us per tick */
        .trans_queue_depth = 4,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&tx_cfg, &s_chan[idx]));

    /* WS2812B 800 kHz timing at 10 MHz: T0H=0.3us(3), T0L=0.9us(9), T1H=0.6us(6), T1L=0.6us(6) */
    rmt_bytes_encoder_config_t bytes_cfg = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 },
        .bit1 = { .level0 = 1, .duration0 = 6, .level1 = 0, .duration1 = 6 },
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&bytes_cfg, &s_enc[idx]));
    ESP_ERROR_CHECK(rmt_enable(s_chan[idx]));
    ESP_LOGI(TAG, "RMT LED output %u initialized on GPIO %u", idx, gpio);
    return ESP_OK;
}

esp_err_t vyra_led_hw_init(const vyra_output_config_t *outputs, uint8_t count) {
    build_gamma_lut();
    if (count > VYRA_MAX_OUTPUTS) count = VYRA_MAX_OUTPUTS;
    for (uint8_t i = 0; i < count; ++i) {
        ESP_ERROR_CHECK(init_channel(i, outputs[i].gpio));
    }
    return ESP_OK;
}

uint32_t vyra_led_estimate_current_ma(const vyra_rgb_t *pixels, uint16_t count) {
    uint32_t sum_channels = 0;
    for (uint16_t i = 0; i < count; ++i) {
        sum_channels += pixels[i].r + pixels[i].g + pixels[i].b;
    }
    return (uint32_t)(count * 0.8f + ((float)sum_channels / 255.0f) * 18.0f);
}

esp_err_t vyra_led_hw_show(uint8_t output_id, const vyra_rgb_t *pixels, uint16_t count,
                           vyra_color_order_t order, uint8_t global_brightness, uint16_t max_current_ma) {
    if (output_id >= VYRA_MAX_OUTPUTS || !s_chan[output_id] || !pixels || count == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    if (count > VYRA_MAX_PIXELS_PER_OUT) count = VYRA_MAX_PIXELS_PER_OUT;

    float bright_scale = (float)global_brightness / 255.0f;
    uint32_t est_ma = (uint32_t)((float)vyra_led_estimate_current_ma(pixels, count) * bright_scale);
    if (est_ma > max_current_ma && est_ma > 0) {
        bright_scale *= (float)max_current_ma / (float)est_ma;
    }

    uint8_t *wire = s_wire_buf;
    for (uint16_t i = 0; i < count; ++i) {
        uint8_t r = s_gamma_lut[(uint8_t)(pixels[i].r * bright_scale)];
        uint8_t g = s_gamma_lut[(uint8_t)(pixels[i].g * bright_scale)];
        uint8_t b = s_gamma_lut[(uint8_t)(pixels[i].b * bright_scale)];
        uint8_t *p = &wire[i * 3U];
        switch (order) {
            case VYRA_COLOR_RGB: p[0] = r; p[1] = g; p[2] = b; break;
            case VYRA_COLOR_BRG: p[0] = b; p[1] = r; p[2] = g; break;
            case VYRA_COLOR_RBG: p[0] = r; p[1] = b; p[2] = g; break;
            case VYRA_COLOR_GBR: p[0] = g; p[1] = b; p[2] = r; break;
            case VYRA_COLOR_BGR: p[0] = b; p[1] = g; p[2] = r; break;
            case VYRA_COLOR_GRB:
            default:             p[0] = g; p[1] = r; p[2] = b; break;
        }
    }

    rmt_transmit_config_t tx_cfg = { .loop_count = 0 };
    ESP_ERROR_CHECK(rmt_transmit(s_chan[output_id], s_enc[output_id], wire, count * 3U, &tx_cfg));
    return rmt_tx_wait_all_done(s_chan[output_id], 50);
}
