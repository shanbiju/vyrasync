#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "vyra_espnow_sync.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "vyra_relay";

#define RELAY_COUNT   5
#define NUM_PATTERNS  100
#define MODE_VYRA_SYNC 105
#define TOTAL_MODES   106 /* 0..4 primary, 5..104 patterns, 105=VYRA Beat Sync */

/* Relay 1..5 -> P4, P18, P19, P21, P22 */
static const gpio_num_t s_relay_pins[RELAY_COUNT] = {
    GPIO_NUM_4, GPIO_NUM_18, GPIO_NUM_19, GPIO_NUM_21, GPIO_NUM_22
};

static bool s_relay_on[RELAY_COUNT] = {true, true, true, true, true};
static bool s_active_low = true;
static uint8_t s_mode = 0;         /* 0=Manual, 1=Auto, 2=RandomAuto, 3=AllON, 4=AllOFF, 5..104=Patterns 1..100 */
static uint8_t s_auto_pat = 0;     /* 0..99 active pattern when s_mode==1 or 2 */
static uint16_t s_speed_ms = 220;  /* 60..2000 ms */
static uint16_t s_hold_sec = 10;   /* Auto-mode pattern hold seconds */
static uint8_t s_shuffle[NUM_PATTERNS];
static uint8_t s_shuf_pos = 0;

/* ESP-NOW live sync state from VYRA Core */
static volatile int64_t s_last_sync_us = 0;
static volatile uint8_t s_sync_state = 0;
static volatile uint8_t s_sync_style = 0;
static volatile bool s_sync_pending_beat = false;
static volatile bool s_sync_pending_drop = false;

static void on_espnow_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    (void)info;
    if (!data || len != (int)sizeof(vyra_espnow_sync_t)) return;
    vyra_espnow_sync_t pkt;
    memcpy(&pkt, data, sizeof(pkt));
    if (pkt.magic != VYRA_ESPNOW_MAGIC) return;

    s_last_sync_us = esp_timer_get_time();
    s_sync_state = pkt.music_state;
    if (pkt.sudden_drop || pkt.beat_style != s_sync_style) {
        s_sync_style = pkt.beat_style;
        s_sync_pending_drop = true;
    }
    if (pkt.beat_hit) {
        s_sync_pending_beat = true;
    }
}

#define VYRA_NVS_MAGIC 0x56593130UL /* VY10 */
#define VYRA_NVS_NS    "vyra_rel"
#define VYRA_NVS_KEY   "state5_100"

typedef struct {
    uint32_t magic;
    uint8_t  mode;
    uint8_t  auto_pat;
    uint8_t  active_low;
    uint8_t  relay_mask;
    uint16_t speed_ms;
    uint16_t hold_sec;
} vyra_nvs_state_t;

static void init_shuffle(void) {
    for (int i = 0; i < NUM_PATTERNS; ++i) s_shuffle[i] = (uint8_t)i;
    for (int i = NUM_PATTERNS - 1; i > 0; --i) {
        int j = (int)(esp_random() % (uint32_t)(i + 1));
        uint8_t tmp = s_shuffle[i];
        s_shuffle[i] = s_shuffle[j];
        s_shuffle[j] = tmp;
    }
    s_shuf_pos = 0;
}

static void save_state_nvs(void) {
    vyra_nvs_state_t st = {
        .magic = VYRA_NVS_MAGIC,
        .mode = s_mode,
        .auto_pat = s_auto_pat,
        .active_low = s_active_low ? 1 : 0,
        .relay_mask = 0,
        .speed_ms = s_speed_ms,
        .hold_sec = s_hold_sec,
    };
    for (int i = 0; i < RELAY_COUNT; ++i) {
        if (s_relay_on[i]) st.relay_mask |= (uint8_t)(1U << i);
    }
    nvs_handle_t h;
    if (nvs_open(VYRA_NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_blob(h, VYRA_NVS_KEY, &st, sizeof(st));
        nvs_commit(h);
        nvs_close(h);
    }
}

static bool load_state_nvs(void) {
    nvs_handle_t h;
    if (nvs_open(VYRA_NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    vyra_nvs_state_t st = {0};
    size_t len = sizeof(st);
    esp_err_t err = nvs_get_blob(h, VYRA_NVS_KEY, &st, &len);
    nvs_close(h);
    if (err != ESP_OK || len != sizeof(st) || st.magic != VYRA_NVS_MAGIC) return false;

    s_mode = (st.mode < TOTAL_MODES) ? st.mode : 0;
    s_auto_pat = (st.auto_pat < NUM_PATTERNS) ? st.auto_pat : 0;
    s_active_low = (st.active_low != 0);
    s_speed_ms = (st.speed_ms >= 60 && st.speed_ms <= 2000) ? st.speed_ms : 220;
    s_hold_sec = (st.hold_sec >= 3 && st.hold_sec <= 300) ? st.hold_sec : 10;
    for (int i = 0; i < RELAY_COUNT; ++i) {
        s_relay_on[i] = ((st.relay_mask >> i) & 1U) != 0;
    }
    return true;
}

static void apply_mask(uint8_t mask) {
    for (int i = 0; i < RELAY_COUNT; ++i) {
        bool on = ((mask >> i) & 1U) != 0;
        s_relay_on[i] = on;
        int lvl = on ? (s_active_low ? 0 : 1) : (s_active_low ? 1 : 0);
        gpio_set_level(s_relay_pins[i], lvl);
    }
}

static void apply_relays(void) {
    for (int i = 0; i < RELAY_COUNT; ++i) {
        int lvl = s_relay_on[i] ? (s_active_low ? 0 : 1) : (s_active_low ? 1 : 0);
        gpio_set_level(s_relay_pins[i], lvl);
    }
}

static void init_relays_from_state(bool restored) {
    uint64_t mask = 0;
    for (int i = 0; i < RELAY_COUNT; ++i) {
        if (!restored) s_relay_on[i] = true;
        int lvl = s_relay_on[i] ? (s_active_low ? 0 : 1) : (s_active_low ? 1 : 0);
        gpio_set_level(s_relay_pins[i], lvl);
        mask |= (1ULL << s_relay_pins[i]);
    }
    gpio_config_t io = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);
    if (s_mode == 3) apply_mask(0x1F);
    else if (s_mode == 4) apply_mask(0x00);
    else apply_relays();
    ESP_LOGI(TAG, "5-Ch Relays ready (%s, mode=%u, active_%s)",
             restored ? "restored from NVS" : "default all ON",
             s_mode, s_active_low ? "LOW" : "HIGH");
}

/* 100 distinct 5-bit pattern generators (p = 0..99, step = 0..) */
static uint8_t rev5(uint8_t m) {
    uint8_t r = 0;
    for (int i = 0; i < 5; ++i) if (m & (1U << i)) r |= (uint8_t)(1U << (4 - i));
    return r;
}

static uint8_t eval_pattern_mask(uint8_t p, uint32_t step, uint16_t *dur_mul_pct) {
    *dur_mul_pct = 100;
    static const uint8_t pp5[8]   = {0x01,0x02,0x04,0x08,0x10,0x08,0x04,0x02};
    static const uint8_t c_out[3] = {0x04,0x0A,0x11};
    static const uint8_t c_in[3]  = {0x11,0x0A,0x04};
    static const uint8_t bld[6]   = {0x00,0x01,0x03,0x07,0x0F,0x1F};
    static const uint8_t drp[6]   = {0x1F,0x1E,0x1C,0x18,0x10,0x00};
    static const uint8_t cbld[4]  = {0x00,0x04,0x0E,0x1F};
    static const uint8_t obld[4]  = {0x00,0x11,0x1B,0x1F};
    static const uint8_t hb[8]    = {0x1F,0x04,0x1F,0x00,0x00,0x00,0x0E,0x00};
    static const uint8_t hb2[8]   = {0x04,0x0E,0x1F,0x0E,0x00,0x00,0x00,0x00};

    switch (p) {
        case 0:  return (uint8_t)(1U << (step % 5U));                                       /* 01. Forward Chase */
        case 1:  return (uint8_t)(1U << (4U - (step % 5U)));                                /* 02. Reverse Chase */
        case 2:  return pp5[step % 8U];                                                     /* 03. Ping Pong */
        case 3:  return (uint8_t)((0x03U << (step % 5U)) | (0x03U >> (5U - (step % 5U)))) & 0x1F; /* 04. Double Chase */
        case 4:  return rev5((uint8_t)((0x03U << (step % 5U)) | (0x03U >> (5U - (step % 5U)))) & 0x1F); /* 05. Rev Double Chase */
        case 5:  return (uint8_t)((0x07U << (step % 5U)) | (0x07U >> (5U - (step % 5U)))) & 0x1F; /* 06. Triple Chase */
        case 6:  return rev5((uint8_t)((0x07U << (step % 5U)) | (0x07U >> (5U - (step % 5U)))) & 0x1F); /* 07. Rev Triple Chase */
        case 7:  return (uint8_t)(0x1FU ^ (1U << (step % 5U)));                             /* 08. Inverse Chase (1 OFF) */
        case 8:  return (uint8_t)(0x1FU ^ (1U << (4U - (step % 5U))));                      /* 09. Rev Inverse Chase */
        case 9:  return (uint8_t)(pp5[step % 8U] | pp5[(step + 1U) % 8U]);                  /* 10. Knight Rider */
        case 10: return (uint8_t)(rev5(pp5[step % 8U]) | 0x04U);                            /* 11. Knight Rider + Center */
        case 11: return c_out[step % 3U];                                                   /* 12. Center Out */
        case 12: return c_in[step % 3U];                                                    /* 13. Outside In */
        case 13: return (step % 2U == 0U) ? 0x15U : 0x0AU;                                  /* 14. Odd / Even */
        case 14: return (step % 2U == 0U) ? 0x0AU : 0x15U;                                  /* 15. Even / Odd */
        case 15: return (step % 2U == 0U) ? 0x1FU : 0x00U;                                  /* 16. All Flash */
        case 16: *dur_mul_pct = 75; return (step % 4U == 0U) ? 0x1FU : 0x00U;               /* 17. Strobe Burst */
        case 17: return (uint8_t)(1U << ((step * 2U) % 5U));                                /* 18. Skip-2 Chase */
        case 18: return (uint8_t)(1U << ((step * 3U) % 5U));                                /* 19. Skip-3 Chase */
        case 19: return bld[step % 6U];                                                     /* 20. Sequential Build */
        case 20: return drp[step % 6U];                                                     /* 21. Sequential Drop */
        case 21: return rev5(bld[step % 6U]);                                               /* 22. Reverse Build */
        case 22: return rev5(drp[step % 6U]);                                               /* 23. Reverse Drop */
        case 23: return (step % 10U < 5U) ? bld[step % 5U] : drp[step % 5U];                /* 24. Build & Drop */
        case 24: return rev5((step % 10U < 5U) ? bld[step % 5U] : drp[step % 5U]);          /* 25. Rev Build & Drop */
        case 25: return cbld[step % 4U];                                                    /* 26. Center Build */
        case 26: return (uint8_t)(0x1FU ^ cbld[step % 4U]);                                 /* 27. Center Clear */
        case 27: return obld[step % 4U];                                                    /* 28. Outside Build */
        case 28: return (uint8_t)(0x1FU ^ obld[step % 4U]);                                 /* 29. Outside Clear */
        case 29: return (step % 6U < 3U) ? cbld[step % 3U] : cbld[3U - (step % 3U)];        /* 30. Pyramid Pulse */
        case 30: return hb[step % 8U];                                                      /* 31. Heartbeat */
        case 31: return hb2[step % 8U];                                                     /* 32. Double Heartbeat */
        case 32: *dur_mul_pct = (step % 5U == 0U) ? 60 : 140; return (step % 5U == 0U) ? 0x1FU : 0x01U; /* 33. Thunder Flash */
        case 33: *dur_mul_pct = 65; return ((step % 6U == 0U) || (step % 6U == 2U)) ? 0x1FU : 0x00U;   /* 34. Lightning Strike */
        case 34: return (step % 4U < 2U) ? 0x03U : 0x18U;                                   /* 35. Police Flash */
        case 35: return (step % 4U == 0U) ? 0x03U : ((step % 4U == 2U) ? 0x18U : 0x04U);    /* 36. Emergency Split */
        case 36: return (step % 2U == 0U) ? 0x11U : 0x0EU;                                  /* 37. Wings vs Body */
        case 37: return (step % 2U == 0U) ? 0x1BU : 0x04U;                                  /* 38. Sides vs Center */
        case 38: return (step % 3U == 0U) ? 0x03U : ((step % 3U == 1U) ? 0x04U : 0x18U);    /* 39. Tri-Zone Step */
        case 39: return (step % 3U == 0U) ? 0x18U : ((step % 3U == 1U) ? 0x04U : 0x03U);    /* 40. Rev Tri-Zone */
        case 40: return (uint8_t)(step & 0x1FU);                                            /* 41. Binary Counter */
        case 41: return (uint8_t)(31U - (step & 0x1FU));                                    /* 42. Reverse Binary */
        case 42: { uint32_t g = (step & 0x1FU) ^ ((step & 0x1FU) >> 1); return (uint8_t)g; }/* 43. Gray Code */
        case 43: return (uint8_t)((step * 13U + 5U) & 0x1FU);                               /* 44. Binary Shuffle */
        case 44: return (uint8_t)(((step * 37U) ^ (step >> 2)) & 0x1FU);                    /* 45. Random Matrix */
        case 45: return (step % 4U == 0U) ? 0x01U : ((step % 4U == 1U) ? 0x06U : ((step % 4U == 2U) ? 0x18U : 0x00U)); /* 46. Wave Motion */
        case 46: return rev5((step % 4U == 0U) ? 0x01U : ((step % 4U == 1U) ? 0x06U : ((step % 4U == 2U) ? 0x18U : 0x00U))); /* 47. Reverse Wave */
        case 47: return (uint8_t)((0x05U << (step % 3U)) & 0x1FU);                          /* 48. Twin Gap Wave */
        case 48: return (uint8_t)((0x09U << (step % 2U)) & 0x1FU);                          /* 49. Wide Pair Wave */
        case 49: return (uint8_t)(pp5[step % 8U] | 0x01U);                                  /* 50. Anchor Left Wave */
        case 50: return (uint8_t)(pp5[step % 8U] | 0x10U);                                  /* 51. Anchor Right Wave */
        case 51: return (uint8_t)(pp5[step % 8U] | 0x11U);                                  /* 52. Framed Ping Pong */
        case 52: { uint8_t a = (uint8_t)(1U << (step % 5U)); uint8_t b = (uint8_t)(1U << ((step + 2U) % 5U)); return (uint8_t)(a | b); } /* 53. Twin Snake */
        case 53: { uint8_t a = (uint8_t)(1U << (4U - (step % 5U))); uint8_t b = (uint8_t)(1U << (4U - ((step + 2U) % 5U))); return (uint8_t)(a | b); } /* 54. Rev Twin Snake */
        case 54: return (step % 2U == 0U) ? 0x15U : 0x04U;                                  /* 55. Star Twinkle */
        case 55: return (step % 3U == 0U) ? 0x11U : ((step % 3U == 1U) ? 0x0AU : 0x15U);    /* 56. Ripple Cascade */
        case 56: return (step % 3U == 0U) ? 0x15U : ((step % 3U == 1U) ? 0x0AU : 0x11U);    /* 57. Rev Ripple */
        case 57: return (step % 2U == 0U) ? 0x07U : 0x1CU;                                  /* 58. Overlap Triple */
        case 58: return (step % 2U == 0U) ? 0x0FU : 0x1EU;                                  /* 59. Overlap Quad */
        case 59: return (step % 4U == 0U) ? 0x01U : ((step % 4U == 1U) ? 0x10U : ((step % 4U == 2U) ? 0x02U : 0x08U)); /* 60. Cross Over */
        case 60: return (step % 4U == 0U) ? 0x10U : ((step % 4U == 1U) ? 0x01U : ((step % 4U == 2U) ? 0x08U : 0x02U)); /* 61. Rev Cross Over */
        case 61: return (step % 5U == 0U) ? 0x04U : (uint8_t)(1U << (step % 5U));           /* 62. Center Spark */
        case 62: return (step % 6U < 3U) ? (uint8_t)(1U << (step % 3U)) : (uint8_t)(1U << (4U - (step % 3U))); /* 63. Split Bounce */
        case 63: return (step % 4U == 0U) ? 0x0CU : ((step % 4U == 1U) ? 0x06U : ((step % 4U == 2U) ? 0x03U : 0x18U)); /* 64. Pair Rotation */
        case 64: return (step % 4U == 0U) ? 0x07U : ((step % 4U == 1U) ? 0x0EU : ((step % 4U == 2U) ? 0x1CU : 0x13U)); /* 65. Triple Rotation */
        case 65: return (step % 5U == 0U) ? 0x1EU : ((step % 5U == 1U) ? 0x1DU : ((step % 5U == 2U) ? 0x1BU : ((step % 5U == 3U) ? 0x17U : 0x0FU))); /* 66. Quad Rotation */
        case 66: *dur_mul_pct = 130; return (step % 2U == 0U) ? 0x03U : 0x18U;              /* 67. Railroad Crossing */
        case 67: *dur_mul_pct = 80;  return (uint8_t)(bld[step % 5U + 1U]);                /* 68. Runway Lights */
        case 68: *dur_mul_pct = 80;  return rev5((uint8_t)(bld[step % 5U + 1U]));          /* 69. Takeoff Sequence */
        case 69: *dur_mul_pct = 80;  return drp[step % 5U];                                /* 70. Landing Sequence */
        case 70: return (step % 4U == 0U) ? 0x01U : ((step % 4U == 1U) ? 0x03U : ((step % 4U == 2U) ? 0x06U : 0x0CU)); /* 71. Block Shift */
        case 71: return rev5((step % 4U == 0U) ? 0x01U : ((step % 4U == 1U) ? 0x03U : ((step % 4U == 2U) ? 0x06U : 0x0CU))); /* 72. Rev Block Shift */
        case 72: return (step % 4U == 0U) ? 0x04U : ((step % 4U == 1U) ? 0x0EU : ((step % 4U == 2U) ? 0x1FU : 0x00U)); /* 73. Expanding Burst */
        case 73: return (step % 4U == 0U) ? 0x1FU : ((step % 4U == 1U) ? 0x0EU : ((step % 4U == 2U) ? 0x04U : 0x00U)); /* 74. Contracting Burst */
        case 74: return (step % 6U == 0U) ? 0x01U : ((step % 6U == 1U) ? 0x02U : ((step % 6U == 2U) ? 0x04U : ((step % 6U == 3U) ? 0x08U : ((step % 6U == 4U) ? 0x10U : 0x1FU)))); /* 75. Domino Finale */
        case 75: return rev5((step % 6U == 0U) ? 0x01U : ((step % 6U == 1U) ? 0x02U : ((step % 6U == 2U) ? 0x04U : ((step % 6U == 3U) ? 0x08U : ((step % 6U == 4U) ? 0x10U : 0x1FU))))); /* 76. Rev Domino Finale */
        case 76: return (step % 2U == 0U) ? 0x19U : 0x06U;                                  /* 77. Asymmetric Split */
        case 77: return (step % 2U == 0U) ? 0x13U : 0x0CU;                                  /* 78. Asymmetric Flip */
        case 78: return (step % 3U == 0U) ? 0x05U : ((step % 3U == 1U) ? 0x0AU : 0x14U);    /* 79. 3-Step Skip Pair */
        case 79: return (step % 3U == 0U) ? 0x14U : ((step % 3U == 1U) ? 0x0AU : 0x05U);    /* 80. Rev 3-Step Skip */
        case 80: *dur_mul_pct = 140; return (step % 2U == 0U) ? 0x0EU : 0x11U;              /* 81. Slow Center/Edges */
        case 81: *dur_mul_pct = 65;  return (step % 2U == 0U) ? 0x15U : 0x0AU;              /* 82. Hyper Odd/Even */
        case 82: *dur_mul_pct = 65;  return (uint8_t)(1U << (step % 5U));                   /* 83. Hyper Forward */
        case 83: *dur_mul_pct = 65;  return (uint8_t)(1U << (4U - (step % 5U)));            /* 84. Hyper Reverse */
        case 84: return (step % 8U < 4U) ? (uint8_t)(1U << (step % 4U)) : (uint8_t)(0x10U >> (step % 4U)); /* 85. Pendulum */
        case 85: return (step % 4U == 0U) ? 0x11U : ((step % 4U == 1U) ? 0x02U : ((step % 4U == 2U) ? 0x04U : 0x08U)); /* 86. Outer Jump */
        case 86: return (step % 5U == 0U) ? 0x03U : ((step % 5U == 1U) ? 0x06U : ((step % 5U == 2U) ? 0x0CU : ((step % 5U == 3U) ? 0x18U : 0x11U))); /* 87. Wrap Pair */
        case 87: return (step % 4U == 0U) ? 0x1FU : ((step % 4U == 1U) ? 0x15U : ((step % 4U == 2U) ? 0x04U : 0x00U)); /* 88. Fade Out Sim */
        case 88: return (step % 4U == 0U) ? 0x04U : ((step % 4U == 1U) ? 0x0EU : ((step % 4U == 2U) ? 0x15U : 0x1FU)); /* 89. Fade In Sim */
        case 89: *dur_mul_pct = (step % 2U == 0U) ? 70 : 140; return (step % 2U == 0U) ? 0x1FU : 0x04U; /* 90. Pulse Train */
        case 90: return (step % 6U == 0U) ? 0x01U : ((step % 6U == 1U) ? 0x04U : ((step % 6U == 2U) ? 0x10U : ((step % 6U == 3U) ? 0x08U : ((step % 6U == 4U) ? 0x02U : 0x04U)))); /* 91. Zigzag */
        case 91: return rev5((step % 6U == 0U) ? 0x01U : ((step % 6U == 1U) ? 0x04U : ((step % 6U == 2U) ? 0x10U : ((step % 6U == 3U) ? 0x08U : ((step % 6U == 4U) ? 0x02U : 0x04U))))); /* 92. Rev Zigzag */
        case 92: return (step % 3U == 0U) ? 0x1DU : ((step % 3U == 1U) ? 0x17U : 0x0BU);    /* 93. Moving Dark Gap */
        case 93: return (step % 4U == 0U) ? 0x1BU : ((step % 4U == 1U) ? 0x0EU : ((step % 4U == 2U) ? 0x15U : 0x1FU)); /* 94. Festival Mix */
        case 94: return (step % 4U == 0U) ? 0x09U : ((step % 4U == 1U) ? 0x12U : ((step % 4U == 2U) ? 0x06U : 0x0CU)); /* 95. Carnival */
        case 95: return (step % 4U == 0U) ? 0x04U : ((step % 4U == 1U) ? 0x1BU : ((step % 4U == 2U) ? 0x0AU : 0x15U)); /* 96. Disco Dance */
        case 96: *dur_mul_pct = 75; return (step % 3U == 0U) ? 0x1FU : ((step % 3U == 1U) ? 0x0AU : 0x11U); /* 97. Party Flash */
        case 97: return (uint8_t)(((step * 7U + 3U) ^ (step * 11U)) & 0x1FU);              /* 98. Chaos Mode */
        case 98: return (step % 8U < 4U) ? pp5[step % 4U] : c_out[step % 3U];               /* 99. Pattern Fusion */
        case 99:
        default: {
            uint8_t sub = (uint8_t)((step / 8U) % 4U);
            if (sub == 0U) return (uint8_t)(1U << (step % 5U));
            if (sub == 1U) return c_out[step % 3U];
            if (sub == 2U) return (step % 2U == 0U) ? 0x15U : 0x0AU;
            return (step % 2U == 0U) ? 0x1FU : 0x00U;                                       /* 100. Grand Finale */
        }
    }
}

static const char *HTML_PAGE =
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>VYRA 5-Channel Relay (105 Modes)</title>"
    "<style>body{font-family:sans-serif;background:#0b0f19;color:#e2e8f0;padding:14px;max-width:560px;margin:auto}"
    "button,select,input{padding:8px 11px;margin:3px;border-radius:8px;border:1px solid #334155;background:#1e293b;color:#fff;font-size:14px}"
    ".on{background:#16a34a;border-color:#22c55e}.pri{background:#7c3aed;border-color:#8b5cf6}"
    ".card{background:#111827;padding:12px;border-radius:10px;margin:10px 0}.row{display:flex;flex-wrap:wrap;align-items:center;gap:6px}</style></head><body>"
    "<h2>VYRA 5-Ch Relay (105 Modes)</h2>"
    "<div class='card row'>"
    "<button class='pri' onclick=\"cmd('/api?mode=105')\">VYRA Sync ON</button>"
    "<button onclick=\"cmd('/api?mode=0')\">Sync OFF (Manual)</button>"
    "<button class='on' onclick=\"cmd('/api?mode=3')\">ALL ON</button>"
    "<button onclick=\"cmd('/api?mode=4')\">ALL OFF</button>"
    "<button class='pri' onclick=\"cmd('/api?mode=1')\">Auto Mode</button>"
    "<button class='pri' onclick=\"cmd('/api?mode=2')\">Random Auto</button>"
    "<button onclick=\"cmd('/api?mode=0')\">Manual</button>"
    "<button onclick=\"cmd('/api?inv=1')\">Flip Low/High</button>"
    "</div><div class='card'>"
    "<div class='row'><label>Mode / Pattern:</label>"
    "<button onclick=\"stepPat(-1)\">&lt; Prev</button>"
    "<button onclick=\"stepPat(1)\">Next &gt;</button>"
    "<span id='curLbl' style='color:#22d3ee;font-weight:bold'></span>"
    "<span id='syncLbl' style='color:#a855f7;font-size:12px;margin-left:6px'></span></div>"
    "<div class='row'><input id='srch' placeholder='Search 100 patterns...' oninput='filterPats()' style='flex:1'>"
    "<select id='md' onchange=\"cmd('/api?mode='+this.value)\" style='flex:2'></select></div>"
    "<div class='row'><label>Speed ms:</label><input id='sp' type='range' min='60' max='1500' value='220' oninput='spV.textContent=this.value' onchange=\"cmd('/api?spd='+this.value)\"><span id='spV'>220</span>"
    "<label>Hold s:</label><input id='hd' type='number' min='3' max='300' value='10' style='width:64px' onchange=\"cmd('/api?hold='+this.value)\"></div>"
    "</div><div class='card row' id='btns'></div>"
    "<script>"
    "const NAMES=['Manual Mode','Auto Mode (All 100)','Random Auto Mode','All ON','All OFF',"
    "'1. Forward Chase','2. Reverse Chase','3. Ping Pong','4. Double Chase','5. Rev Double Chase',"
    "'6. Triple Chase','7. Rev Triple Chase','8. Inverse Chase','9. Rev Inverse Chase','10. Knight Rider',"
    "'11. Knight Rider + C','12. Center Out','13. Outside In','14. Odd / Even','15. Even / Odd',"
    "'16. All Flash','17. Strobe Burst','18. Skip-2 Chase','19. Skip-3 Chase','20. Sequential Build',"
    "'21. Sequential Drop','22. Reverse Build','23. Reverse Drop','24. Build & Drop','25. Rev Build & Drop',"
    "'26. Center Build','27. Center Clear','28. Outside Build','29. Outside Clear','30. Pyramid Pulse',"
    "'31. Heartbeat','32. Double Heartbeat','33. Thunder Flash','34. Lightning Strike','35. Police Flash',"
    "'36. Emergency Split','37. Wings vs Body','38. Sides vs Center','39. Tri-Zone Step','40. Rev Tri-Zone',"
    "'41. Binary Counter','42. Reverse Binary','43. Gray Code','44. Binary Shuffle','45. Random Matrix',"
    "'46. Wave Motion','47. Reverse Wave','48. Twin Gap Wave','49. Wide Pair Wave','50. Anchor Left Wave',"
    "'51. Anchor Right Wave','52. Framed Ping Pong','53. Twin Snake','54. Rev Twin Snake','55. Star Twinkle',"
    "'56. Ripple Cascade','57. Rev Ripple','58. Overlap Triple','59. Overlap Quad','60. Cross Over',"
    "'61. Rev Cross Over','62. Center Spark','63. Split Bounce','64. Pair Rotation','65. Triple Rotation',"
    "'66. Quad Rotation','67. Railroad Crossing','68. Runway Lights','69. Takeoff Seq','70. Landing Seq',"
    "'71. Block Shift','72. Rev Block Shift','73. Expanding Burst','74. Contracting Burst','75. Domino Finale',"
    "'76. Rev Domino Finale','77. Asymmetric Split','78. Asymmetric Flip','79. 3-Step Skip','80. Rev 3-Step Skip',"
    "'81. Slow Center/Edges','82. Hyper Odd/Even','83. Hyper Forward','84. Hyper Reverse','85. Pendulum',"
    "'86. Outer Jump','87. Wrap Pair','88. Fade Out Sim','89. Fade In Sim','90. Pulse Train',"
    "'91. Zigzag','92. Rev Zigzag','93. Moving Dark Gap','94. Festival Mix','95. Carnival',"
    "'96. Disco Dance','97. Party Flash','98. Chaos Mode','99. Pattern Fusion','100. Grand Finale','VYRA Beat Sync (Paired)'];"
    "let curMode=0;"
    "function filterPats(){const q=srch.value.toLowerCase();md.innerHTML=NAMES.map((n,i)=>({n,i})).filter(x=>!q||x.n.toLowerCase().includes(q)).map(x=>`<option value='${x.i}'>${x.n}</option>`).join('');md.value=curMode;}"
    "async function cmd(u){const r=await fetch(u);draw(await r.json());}"
    "function stepPat(d){let m=(curMode<5||curMode===105)?5:(((curMode-5+d+100)%100)+5);cmd('/api?mode='+m);}"
    "function draw(s){curMode=s.mode;md.value=s.mode;sp.value=s.speed;spV.textContent=s.speed;hd.value=s.hold;"
    "curLbl.textContent=(s.mode===1||s.mode===2||s.mode===105)?(NAMES[s.mode]+' -> '+NAMES[5+s.auto_pat]):NAMES[s.mode];"
    "syncLbl.textContent=s.vyra_paired?'[VYRA Core Paired]':'[Waiting for VYRA Core]';"
    "const p=[4,18,19,21,22];"
    "btns.innerHTML=s.relays.map((v,i)=>`<button class='${v?'on':''}' onclick=\"cmd('/api?ch=${i}')\">R${i+1} (P${p[i]}): ${v?'ON':'OFF'}</button>`).join('');}"
    "filterPats();cmd('/api');setInterval(()=>cmd('/api'),1500);"
    "</script></body></html>";

static esp_err_t root_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, HTML_PAGE);
}

static esp_err_t api_handler(httpd_req_t *req) {
    char q[96] = {0};
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) {
        char val[16];
        bool changed = false;
        if (httpd_query_key_value(q, "ch", val, sizeof(val)) == ESP_OK) {
            int ch = atoi(val);
            if (ch >= 0 && ch < RELAY_COUNT) {
                s_mode = 0;
                s_relay_on[ch] = !s_relay_on[ch];
                apply_relays();
                changed = true;
            }
        }
        if (httpd_query_key_value(q, "inv", val, sizeof(val)) == ESP_OK) {
            s_active_low = !s_active_low;
            apply_relays();
            changed = true;
        }
        if (httpd_query_key_value(q, "mode", val, sizeof(val)) == ESP_OK) {
            int m = atoi(val);
            if (m >= 0 && m < TOTAL_MODES) {
                s_mode = (uint8_t)m;
                if (s_mode == 3) apply_mask(0x1F);
                else if (s_mode == 4) apply_mask(0x00);
                else if (s_mode == 2) { init_shuffle(); s_auto_pat = s_shuffle[0]; }
                changed = true;
            }
        }
        if (httpd_query_key_value(q, "spd", val, sizeof(val)) == ESP_OK) {
            int sp = atoi(val);
            if (sp >= 60 && sp <= 2000) { s_speed_ms = (uint16_t)sp; changed = true; }
        }
        if (httpd_query_key_value(q, "hold", val, sizeof(val)) == ESP_OK) {
            int hd = atoi(val);
            if (hd >= 3 && hd <= 300) { s_hold_sec = (uint16_t)hd; changed = true; }
        }
        if (changed) save_state_nvs();
    }

    bool paired = (s_last_sync_us > 0) && ((esp_timer_get_time() - s_last_sync_us) < 3000000LL);
    char buf[224];
    snprintf(buf, sizeof(buf),
             "{\"mode\":%u,\"auto_pat\":%u,\"speed\":%u,\"hold\":%u,\"active_low\":%s,\"vyra_paired\":%s,\"relays\":[%d,%d,%d,%d,%d]}",
             s_mode, s_auto_pat, s_speed_ms, s_hold_sec, s_active_low ? "true" : "false",
             paired ? "true" : "false",
             s_relay_on[0], s_relay_on[1], s_relay_on[2], s_relay_on[3], s_relay_on[4]);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, buf);
}

static void relay_task(void *arg) {
    (void)arg;
    uint32_t step = 0;
    int64_t last_auto_us = esp_timer_get_time();
    while (1) {
        uint16_t dur_pct = 100;
        if (s_mode == MODE_VYRA_SYNC) {
            int64_t now_us = esp_timer_get_time();
            bool paired = (s_last_sync_us > 0) && ((now_us - s_last_sync_us) < 3000000LL);
            if (paired) {
                if (s_sync_state == 0U || s_sync_state == 10U) { /* SILENCE or BREAKDOWN -> blackout */
                    apply_mask(0x00);
                    s_sync_pending_beat = false;
                } else {
                    if (s_sync_pending_drop) {
                        s_sync_pending_drop = false;
                        s_auto_pat = (uint8_t)(s_sync_style % NUM_PATTERNS);
                    }
                    if (s_sync_pending_beat) {
                        s_sync_pending_beat = false;
                        apply_mask(eval_pattern_mask(s_auto_pat, step++, &dur_pct));
                    }
                }
            }
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        } else if (s_mode == 1 || s_mode == 2) {
            int64_t now_us = esp_timer_get_time();
            if ((now_us - last_auto_us) >= (int64_t)s_hold_sec * 1000000LL) {
                last_auto_us = now_us;
                if (s_mode == 1) {
                    s_auto_pat = (uint8_t)((s_auto_pat + 1U) % NUM_PATTERNS);
                } else {
                    s_shuf_pos++;
                    if (s_shuf_pos >= NUM_PATTERNS) {
                        uint8_t prev = s_auto_pat;
                        init_shuffle();
                        if (s_shuffle[0] == prev) s_shuf_pos = 1;
                    }
                    s_auto_pat = s_shuffle[s_shuf_pos];
                }
                save_state_nvs();
            }
            apply_mask(eval_pattern_mask(s_auto_pat, step++, &dur_pct));
        } else if (s_mode >= 5) {
            apply_mask(eval_pattern_mask((uint8_t)(s_mode - 5U), step++, &dur_pct));
        } else {
            vTaskDelay(pdMS_TO_TICKS(80));
            continue;
        }
        uint32_t wait_ms = ((uint32_t)s_speed_ms * dur_pct) / 100U;
        if (wait_ms < 60U) wait_ms = 60U;
        vTaskDelay(pdMS_TO_TICKS(wait_ms));
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }
    init_shuffle();
    bool restored = load_state_nvs();
    init_relays_from_state(restored);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    wifi_config_t ap = {
        .ap = {
            .ssid = "VYRA-Relay",
            .ssid_len = 10,
            .channel = 1,
            .password = "",
            .max_connection = 4,
            .authmode = WIFI_AUTH_OPEN
        }
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_espnow_recv));

    httpd_handle_t srv = NULL;
    httpd_config_t hcfg = HTTPD_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(httpd_start(&srv, &hcfg));
    httpd_uri_t u_root = { .uri = "/", .method = HTTP_GET, .handler = root_handler };
    httpd_uri_t u_api = { .uri = "/api", .method = HTTP_GET, .handler = api_handler };
    httpd_register_uri_handler(srv, &u_root);
    httpd_register_uri_handler(srv, &u_api);

    xTaskCreate(relay_task, "relay_task", 3072, NULL, 5, NULL);
    ESP_LOGI(TAG, "VYRA-Relay ready at http://192.168.4.1 (5-Ch, 105 modes)");
}
