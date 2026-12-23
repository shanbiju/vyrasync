#include "audio/bluetooth_a2dp.h"
#include "audio/pcm_buffer.h"
#include "audio/stereo_separator.h"
#include "calibration/live_length.h"
#include "choreography/cluster_engine.h"
#include "configuration/nvs_config.h"
#include "connectivity/espnow_sync.h"
#include "connectivity/wifi_http_ws.h"
#include "diagnostics/board_diag.h"
#include "dsp/fft.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "intelligence/music_state.h"
#include "led_hardware/rmt_output.h"
#include "nvs_flash.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char *TAG = "vyra_main";

/* Preallocated static engine state (zero dynamic allocation in real-time loops) */
static vyra_pcm_ring_t s_pcm_ring;
static vyra_stereo_state_t s_stereo_state;
static vyra_dsp_t s_dsp;
static vyra_music_intel_t s_intel;
static vyra_choreo_t s_choreo;
static vyra_calibration_t s_cal;
static vyra_config_t s_config;
static vyra_board_info_t s_board;
static vyra_audio_features_t s_latest_feat;
static vyra_music_state_t s_latest_state = VYRA_STATE_SILENCE;

static int16_t s_tmp_l[1024];
static int16_t s_tmp_r[1024];
static float s_tmp_lf[1024];
static float s_tmp_rf[1024];
static vyra_rgb_t s_pixel_bufs[VYRA_MAX_OUTPUTS][VYRA_MAX_PIXELS_PER_OUT];
static char s_telem_json[512];

static void poll_usb_serial_commands(void) {
    static char rx_buf[256];
    static size_t rx_len = 0;
    uint8_t ch = 0;
    while (read(STDIN_FILENO, &ch, 1) == 1) {
        if (ch == '\n' || ch == '\r') {
            if (rx_len > 0) {
                rx_buf[rx_len] = '\0';
                if (rx_buf[0] == '{') {
                    vyra_net_handle_command_json(rx_buf);
                }
                rx_len = 0;
            }
        } else if (rx_len < sizeof(rx_buf) - 1U) {
            rx_buf[rx_len++] = (char)ch;
        }
    }
}

static void engine_task(void *arg) {
    (void)arg;
    fcntl(STDIN_FILENO, F_SETFL, O_NONBLOCK);
    const TickType_t frame_ticks = pdMS_TO_TICKS(16); /* ~60 FPS DSP & LED update */
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t last_telem_ms = 0;

    while (1) {
        vTaskDelayUntil(&last_wake, frame_ticks);
        poll_usb_serial_commands();
        uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000LL);

        size_t frames = vyra_pcm_ring_pop(&s_pcm_ring, s_tmp_l, s_tmp_r, 1024);
        vyra_stereo_analysis_t st_info = { .is_silent = true };
        if (frames > 0) {
            vyra_stereo_analyze(&s_stereo_state, s_tmp_l, s_tmp_r, frames, s_tmp_lf, s_tmp_rf, &st_info);
            vyra_dsp_process(&s_dsp, s_tmp_lf, s_tmp_rf, frames, s_pcm_ring.sample_rate_hz, now_ms, &st_info, &s_latest_feat);
        } else {
            s_latest_feat.timestamp_ms = now_ms;
            s_latest_feat.stereo = st_info;
            s_latest_feat.combined_energy = 0.0f;
            s_latest_feat.beat_detected = false;
            s_latest_feat.onset_detected = false;
        }

        s_latest_state = vyra_intel_update(&s_intel, &s_latest_feat);
        uint32_t prev_bstep = s_choreo.beat_step;
        uint8_t prev_bstyle = s_choreo.beat_style;
        vyra_choreo_step(&s_choreo, 16.0f, &s_latest_feat, s_latest_state, s_config.outputs, VYRA_MAX_OUTPUTS);

        static uint32_t last_espnow_ms = 0;
        bool bhit = (s_choreo.beat_step != prev_bstep);
        bool bdrop = (s_choreo.beat_style != prev_bstyle);
        if (bhit || bdrop || (now_ms - last_espnow_ms >= 200U)) {
            last_espnow_ms = now_ms;
            vyra_espnow_sync_t pkt = {
                .magic = VYRA_ESPNOW_MAGIC,
                .music_state = (uint8_t)s_latest_state,
                .beat_style = s_choreo.beat_style,
                .beat_hit = bhit ? 1U : 0U,
                .sudden_drop = bdrop ? 1U : 0U,
                .sub_bass = (uint8_t)(s_latest_feat.sub_bass * 255.0f),
                .energy = (uint8_t)(s_latest_feat.combined_energy * 255.0f),
                .bpm = (uint8_t)((s_choreo.locked_bpm >= 60.0f && s_choreo.locked_bpm <= 200.0f) ? s_choreo.locked_bpm : 120.0f),
                .palette_idx = s_choreo.palette_idx
            };
            vyra_espnow_tx_send(&pkt);
        }

        for (uint8_t o = 0; o < VYRA_MAX_OUTPUTS; ++o) {
            if (!s_config.outputs[o].enabled) continue;
            if (!s_config.power) {
                memset(s_pixel_bufs[o], 0, s_config.outputs[o].pixel_count * sizeof(vyra_rgb_t));
                vyra_led_hw_show(o, s_pixel_bufs[o], s_config.outputs[o].pixel_count,
                                 s_config.outputs[o].color_order, 0, s_config.outputs[o].max_current_ma);
                continue;
            }
            if (s_cal.active && s_cal.output_id == o) {
                uint16_t cnt = vyra_cal_render(&s_cal, s_pixel_bufs[o], VYRA_MAX_PIXELS_PER_OUT);
                vyra_led_hw_show(o, s_pixel_bufs[o], cnt, s_config.outputs[o].color_order,
                                 255, s_config.outputs[o].max_current_ma);
            } else {
                vyra_choreo_render_output(&s_choreo, &s_config.outputs[o], s_pixel_bufs[o]);
                vyra_led_hw_show(o, s_pixel_bufs[o], s_config.outputs[o].pixel_count,
                                 s_config.outputs[o].color_order, s_config.global_brightness,
                                 s_config.outputs[o].max_current_ma);
            }
        }

        /* Emit WebSocket telemetry at 5 Hz (200 ms) only when a client is connected; UART at 2 Hz (500 ms) */
        if (now_ms - last_telem_ms >= 200U) {
            static uint8_t s_uart_div = 0;
            last_telem_ms = now_ms;
            bool has_ws = vyra_net_has_ws_clients();
            bool do_uart = (!s_latest_feat.stereo.is_silent) && ((++s_uart_div % 3U) == 0U);
            if (has_ws || do_uart) {
                int n = vyra_diag_format_telemetry_json(
                    s_telem_json, sizeof(s_telem_json), &s_latest_feat, s_latest_state,
                    vyra_choreo_active_count(&s_choreo), 43.4f);
                if (n > 0) {
                    if (do_uart) printf("%s\n", s_telem_json);
                    if (has_ws) vyra_net_broadcast_ws(s_telem_json, (size_t)n);
                }
            }
        }
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    vyra_diag_collect_board_info(&s_board);
    vyra_diag_print_boot_banner(&s_board);

    vyra_config_load(&s_config);
    vyra_pcm_ring_init(&s_pcm_ring, 44100);
    vyra_stereo_init(&s_stereo_state, 0.008f, 0.65f);
    vyra_dsp_init(&s_dsp, 1.0f, true);
    vyra_intel_init(&s_intel);
    vyra_choreo_init(&s_choreo);
    s_choreo.mode = s_config.operating_mode;
    s_choreo.stereo_enabled = s_config.stereo_enabled;
    s_choreo.stereo_separation = s_config.stereo_separation;
    s_choreo.swap_lr = s_config.swap_lr;
    s_choreo.stereo_mode = s_config.stereo_mode;
    s_choreo.reduced_flashing = s_config.reduced_flashing;
    s_choreo.anim_pattern = s_config.anim_pattern;
    s_choreo.anim_speed = s_config.anim_speed;
    s_choreo.anim_audio_react = s_config.anim_audio_react;
    s_choreo.pattern_hold_sec = s_config.pattern_hold_sec;
    s_choreo.static_color = s_config.static_color;
    s_choreo.intensity = 0.20f + ((float)s_config.intensity / 255.0f) * 1.30f;
    if (s_config.palette_idx == 255) {
        s_choreo.auto_palette = true;
    } else {
        s_choreo.auto_palette = false;
        s_choreo.palette_idx = s_config.palette_idx;
    }
    vyra_cal_init(&s_cal);

    ESP_ERROR_CHECK(vyra_led_hw_init(s_config.outputs, VYRA_MAX_OUTPUTS));
    ESP_ERROR_CHECK(vyra_bt_a2dp_init(s_config.device_name, &s_pcm_ring));

    static vyra_net_ctx_t net_ctx = {
        .config = &s_config,
        .choreo = &s_choreo,
        .cal = &s_cal,
        .board = &s_board,
        .latest_feat = &s_latest_feat,
        .latest_state = &s_latest_state
    };
    ESP_ERROR_CHECK(vyra_net_start(&net_ctx));
    vyra_espnow_tx_init();

    /* Pin real-time DSP + Choreography + RMT render loop to Core 1 */
    xTaskCreatePinnedToCore(engine_task, "vyra_engine", 8192, NULL, 6, NULL, 1);
    ESP_LOGI(TAG, "VYRA Core startup complete.");
}
