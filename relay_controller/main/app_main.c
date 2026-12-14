#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "vyra_relay";

/* Relay 1..8 -> P4, P18, P19, P21, P22, P23, P32, P33 */
static const gpio_num_t s_relay_pins[8] = {
    GPIO_NUM_4,  GPIO_NUM_18, GPIO_NUM_19, GPIO_NUM_21,
    GPIO_NUM_22, GPIO_NUM_23, GPIO_NUM_32, GPIO_NUM_33
};

static bool s_relay_on[8] = {true, true, true, true, true, true, true, true};
static bool s_active_low = true;
static uint8_t s_mode = 0; /* 0=Manual(All ON initially), 1=Chase, 2=Odd/Even, 3=All Flash */
static uint16_t s_speed_ms = 250;

#define VYRA_NVS_MAGIC 0x56595241UL
#define VYRA_NVS_NS    "vyra_rel"
#define VYRA_NVS_KEY   "state"

typedef struct {
    uint32_t magic;
    uint8_t  mode;
    uint8_t  active_low;
    uint8_t  relay_mask;
    uint16_t speed_ms;
} vyra_nvs_state_t;

static void save_state_nvs(void) {
    vyra_nvs_state_t st = {
        .magic = VYRA_NVS_MAGIC,
        .mode = s_mode,
        .active_low = s_active_low ? 1 : 0,
        .relay_mask = 0,
        .speed_ms = s_speed_ms,
    };
    for (int i = 0; i < 8; ++i) {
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

    s_mode = (st.mode <= 3) ? st.mode : 0;
    s_active_low = (st.active_low != 0);
    s_speed_ms = (st.speed_ms >= 60 && st.speed_ms <= 2000) ? st.speed_ms : 250;
    for (int i = 0; i < 8; ++i) {
        s_relay_on[i] = ((st.relay_mask >> i) & 1U) != 0;
    }
    return true;
}

static void apply_relays(void) {
    for (int i = 0; i < 8; ++i) {
        int lvl = s_relay_on[i] ? (s_active_low ? 0 : 1) : (s_active_low ? 1 : 0);
        gpio_set_level(s_relay_pins[i], lvl);
    }
}

static void init_relays_from_state(bool restored) {
    uint64_t mask = 0;
    for (int i = 0; i < 8; ++i) {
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
    apply_relays();
    ESP_LOGI(TAG, "Relays initialized (%s, mode=%u, active_%s)",
             restored ? "restored from NVS" : "default all ON",
             s_mode, s_active_low ? "LOW" : "HIGH");
}

static const char *HTML_PAGE =
    "<!doctype html><html><head><meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>VYRA 8-Channel Relay</title>"
    "<style>body{font-family:sans-serif;background:#0b0f19;color:#e2e8f0;padding:16px;max-width:520px;margin:auto}"
    "button,select,input{padding:8px 12px;margin:4px;border-radius:8px;border:1px solid #334155;background:#1e293b;color:#fff}"
    ".on{background:#16a34a;border-color:#22c55e}.card{background:#111827;padding:12px;border-radius:10px;margin:10px 0}</style></head><body>"
    "<h2>VYRA 8-Channel Relay (ESP32-S)</h2>"
    "<div class='card'>"
    "<button class='on' onclick=\"cmd('/api?all=1')\">ALL ON</button>"
    "<button onclick=\"cmd('/api?all=0')\">ALL OFF</button>"
    "<button onclick=\"cmd('/api?inv=1')\">Flip Active Low/High</button>"
    "</div><div class='card'>"
    "<label>Mode:</label><select id='md' onchange=\"cmd('/api?mode='+this.value)\">"
    "<option value='0'>Manual</option><option value='1'>Chase</option>"
    "<option value='2'>Odd / Even</option><option value='3'>All Flash</option></select>"
    "<label>Speed ms:</label><input id='sp' type='number' value='250' min='60' max='2000' style='width:72px' onchange=\"cmd('/api?spd='+this.value)\">"
    "</div><div class='card' id='btns'></div>"
    "<script>"
    "async function cmd(u){const r=await fetch(u);draw(await r.json());}"
    "function draw(s){md.value=s.mode;sp.value=s.speed;"
    "const p=[4,18,19,21,22,23,32,33];"
    "btns.innerHTML=s.relays.map((v,i)=>`<button class='${v?'on':''}' onclick=\"cmd('/api?ch=${i}')\">R${i+1} (P${p[i]}): ${v?'ON':'OFF'}</button>`).join('');}"
    "cmd('/api');"
    "</script></body></html>";

static esp_err_t root_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, HTML_PAGE);
}

static esp_err_t api_handler(httpd_req_t *req) {
    char q[96] = {0};
    if (httpd_req_get_url_query_str(req, q, sizeof(q)) == ESP_OK) {
        char val[16];
        if (httpd_query_key_value(q, "all", val, sizeof(val)) == ESP_OK) {
            s_mode = 0;
            bool on = (atoi(val) != 0);
            for (int i = 0; i < 8; ++i) s_relay_on[i] = on;
            apply_relays();
        }
        if (httpd_query_key_value(q, "ch", val, sizeof(val)) == ESP_OK) {
            int ch = atoi(val);
            if (ch >= 0 && ch < 8) {
                s_mode = 0;
                s_relay_on[ch] = !s_relay_on[ch];
                apply_relays();
            }
        }
        if (httpd_query_key_value(q, "inv", val, sizeof(val)) == ESP_OK) {
            s_active_low = !s_active_low;
            apply_relays();
        }
        if (httpd_query_key_value(q, "mode", val, sizeof(val)) == ESP_OK) {
            int m = atoi(val);
            if (m >= 0 && m <= 3) s_mode = (uint8_t)m;
        }
        if (httpd_query_key_value(q, "spd", val, sizeof(val)) == ESP_OK) {
            int sp = atoi(val);
            if (sp >= 60 && sp <= 2000) s_speed_ms = (uint16_t)sp;
        }
        save_state_nvs();
    }

    char buf[192];
    snprintf(buf, sizeof(buf),
             "{\"mode\":%u,\"speed\":%u,\"active_low\":%s,\"relays\":[%d,%d,%d,%d,%d,%d,%d,%d]}",
             s_mode, s_speed_ms, s_active_low ? "true" : "false",
             s_relay_on[0], s_relay_on[1], s_relay_on[2], s_relay_on[3],
             s_relay_on[4], s_relay_on[5], s_relay_on[6], s_relay_on[7]);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, buf);
}

static void relay_task(void *arg) {
    (void)arg;
    uint32_t step = 0;
    while (1) {
        if (s_mode == 1) {
            for (int i = 0; i < 8; ++i) s_relay_on[i] = ((uint32_t)i == (step % 8U));
            apply_relays();
            step++;
        } else if (s_mode == 2) {
            for (int i = 0; i < 8; ++i) s_relay_on[i] = ((i % 2) == (int)(step % 2U));
            apply_relays();
            step++;
        } else if (s_mode == 3) {
            bool on = (step % 2U == 0U);
            for (int i = 0; i < 8; ++i) s_relay_on[i] = on;
            apply_relays();
            step++;
        }
        vTaskDelay(pdMS_TO_TICKS(s_mode == 0 ? 100 : s_speed_ms));
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }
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

    httpd_handle_t srv = NULL;
    httpd_config_t hcfg = HTTPD_DEFAULT_CONFIG();
    ESP_ERROR_CHECK(httpd_start(&srv, &hcfg));
    httpd_uri_t u_root = { .uri = "/", .method = HTTP_GET, .handler = root_handler };
    httpd_uri_t u_api = { .uri = "/api", .method = HTTP_GET, .handler = api_handler };
    httpd_register_uri_handler(srv, &u_root);
    httpd_register_uri_handler(srv, &u_api);

    xTaskCreate(relay_task, "relay_task", 2048, NULL, 5, NULL);
    ESP_LOGI(TAG, "VYRA-Relay ready at http://192.168.4.1 (all 8 relays ON)");
}
