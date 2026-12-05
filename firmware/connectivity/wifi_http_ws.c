#include "connectivity/wifi_http_ws.h"
#include "cJSON.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include <string.h>

static const char *TAG = "vyra_net";
static httpd_handle_t s_server = NULL;
static vyra_net_ctx_t *s_ctx = NULL;
static int s_ws_fds[4] = {-1, -1, -1, -1};

extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[] asm("_binary_index_html_end");

static void track_ws_fd(int fd) {
    for (int i = 0; i < 4; ++i) {
        if (s_ws_fds[i] == fd) return;
    }
    for (int i = 0; i < 4; ++i) {
        if (s_ws_fds[i] < 0) { s_ws_fds[i] = fd; return; }
    }
}

static esp_err_t root_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    size_t len = (size_t)(index_html_end - index_html_start);
    return httpd_resp_send(req, (const char *)index_html_start, (ssize_t)len);
}

static esp_err_t api_device_get(httpd_req_t *req) {
    char buf[256];
    snprintf(buf, sizeof(buf),
             "{\"product\":\"VYRA Core\",\"version\":\"0.1\",\"chip\":\"%s\",\"flash_bytes\":%lu,\"psram_bytes\":%lu}",
             s_ctx->board->chip_model,
             (unsigned long)s_ctx->board->flash_size_bytes,
             (unsigned long)s_ctx->board->psram_size_bytes);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, buf);
}

static const char *mode_to_str(vyra_operating_mode_t m) {
    switch (m) {
        case VYRA_MODE_CONCERT: return "concert";
        case VYRA_MODE_VIBE: return "vibe";
        case VYRA_MODE_RAVE: return "rave";
        case VYRA_MODE_BASS: return "bass";
        case VYRA_MODE_SPECTRUM: return "spectrum";
        case VYRA_MODE_STEREO: return "stereo";
        case VYRA_MODE_AMBIENT: return "ambient";
        case VYRA_MODE_STATIC: return "static";
        case VYRA_MODE_ANIMATED: return "animated";
        case VYRA_MODE_SLEEP: return "sleep";
        case VYRA_MODE_CALIBRATION: return "calibration";
        case VYRA_MODE_AUTOMATIC:
        default: return "automatic";
    }
}

static vyra_operating_mode_t str_to_mode(const char *s) {
    if (!s) return VYRA_MODE_AUTOMATIC;
    if (strcmp(s, "concert") == 0) return VYRA_MODE_CONCERT;
    if (strcmp(s, "vibe") == 0) return VYRA_MODE_VIBE;
    if (strcmp(s, "rave") == 0) return VYRA_MODE_RAVE;
    if (strcmp(s, "bass") == 0) return VYRA_MODE_BASS;
    if (strcmp(s, "spectrum") == 0) return VYRA_MODE_SPECTRUM;
    if (strcmp(s, "stereo") == 0) return VYRA_MODE_STEREO;
    if (strcmp(s, "ambient") == 0) return VYRA_MODE_AMBIENT;
    if (strcmp(s, "static") == 0) return VYRA_MODE_STATIC;
    if (strcmp(s, "animated") == 0) return VYRA_MODE_ANIMATED;
    if (strcmp(s, "sleep") == 0) return VYRA_MODE_SLEEP;
    return VYRA_MODE_AUTOMATIC;
}

static esp_err_t api_status_get(httpd_req_t *req) {
    static char buf[2048];
    int pos = snprintf(
        buf, sizeof(buf),
        "{\"power\":%s,\"brightness\":%u,\"mode\":\"%s\",\"palette\":%d,\"delay_ms\":%u,"
        "\"static_col\":\"#%02x%02x%02x\","
        "\"stereo_enabled\":%s,\"swap_lr\":%s,\"stereo_separation\":%.2f,"
        "\"stereo_mode\":%u,\"reduced_flashing\":%s,\"anim_pattern\":%u,\"anim_speed\":%u,\"intensity\":%u,\"anim_audio_react\":%s,\"pattern_hold_sec\":%u,\"calibrating\":%s,\"outputs\":[",
        s_ctx->config->power ? "true" : "false",
        s_ctx->config->global_brightness,
        mode_to_str(s_ctx->choreo->mode),
        s_ctx->choreo->auto_palette ? -1 : (int)s_ctx->choreo->palette_idx,
        s_ctx->config->sync_delay_bt_ms,
        s_ctx->choreo->static_color.r, s_ctx->choreo->static_color.g, s_ctx->choreo->static_color.b,
        s_ctx->choreo->stereo_enabled ? "true" : "false",
        s_ctx->choreo->swap_lr ? "true" : "false",
        s_ctx->choreo->stereo_separation,
        (unsigned)s_ctx->choreo->stereo_mode,
        s_ctx->choreo->reduced_flashing ? "true" : "false",
        (unsigned)s_ctx->choreo->anim_pattern,
        (unsigned)s_ctx->choreo->anim_speed,
        (unsigned)s_ctx->config->intensity,
        s_ctx->choreo->anim_audio_react ? "true" : "false",
        (unsigned)s_ctx->choreo->pattern_hold_sec,
        s_ctx->cal->active ? "true" : "false");

    for (int i = 0; i < VYRA_MAX_OUTPUTS && pos > 0 && pos < (int)sizeof(buf) - 16; ++i) {
        const vyra_output_config_t *o = &s_ctx->config->outputs[i];
        pos += snprintf(
            buf + pos, sizeof(buf) - (size_t)pos,
            "%s{\"id\":%d,\"gpio\":%u,\"enabled\":%s,\"px\":%u,\"freq\":%u,\"br\":%u,"
            "\"solid\":%s,\"col\":\"#%02x%02x%02x\",\"star\":%s,\"order\":%u,\"rev\":%s}",
            (i > 0) ? "," : "",
            i, (unsigned)o->gpio, o->enabled ? "true" : "false",
            (unsigned)o->pixel_count, (unsigned)o->freq_zone, (unsigned)o->brightness,
            o->solid_override ? "true" : "false",
            o->solid_color.r, o->solid_color.g, o->solid_color.b,
            o->is_star ? "true" : "false",
            (unsigned)o->color_order, o->reversed ? "true" : "false");
    }
    if (pos > 0 && pos < (int)sizeof(buf) - 3) {
        buf[pos++] = ']';
        buf[pos++] = '}';
        buf[pos] = '\0';
    }
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, buf);
}

void vyra_net_handle_command_json(const char *txt) {
    if (!s_ctx || !txt) return;
    cJSON *root = cJSON_Parse(txt);
    if (!root) return;
    const cJSON *type = cJSON_GetObjectItem(root, "type");
    if (!cJSON_IsString(type)) {
        cJSON_Delete(root);
        return;
    }
    const char *t = type->valuestring;
    bool persist = cJSON_IsTrue(cJSON_GetObjectItem(root, "persist"));

    if (strcmp(t, "set_power") == 0) {
        const cJSON *on = cJSON_GetObjectItem(root, "on");
        if (cJSON_IsBool(on)) {
            s_ctx->config->power = cJSON_IsTrue(on);
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_mode") == 0) {
        const cJSON *m = cJSON_GetObjectItem(root, "mode");
        if (cJSON_IsString(m)) {
            vyra_operating_mode_t parsed = str_to_mode(m->valuestring);
            s_ctx->choreo->mode = parsed;
            s_ctx->config->operating_mode = parsed;
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_brightness") == 0) {
        const cJSON *b = cJSON_GetObjectItem(root, "brightness");
        if (cJSON_IsNumber(b)) {
            int val = b->valueint;
            if (val < 0) val = 0;
            if (val > 255) val = 255;
            s_ctx->config->global_brightness = (uint8_t)val;
            if (persist) vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_delay") == 0) {
        const cJSON *d = cJSON_GetObjectItem(root, "delay_ms");
        if (cJSON_IsNumber(d)) {
            int val = d->valueint;
            if (val < 0) val = 0;
            if (val > 500) val = 500;
            s_ctx->config->sync_delay_bt_ms = (uint16_t)val;
            if (persist) vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_stereo") == 0) {
        const cJSON *en = cJSON_GetObjectItem(root, "enabled");
        const cJSON *sw = cJSON_GetObjectItem(root, "swap_lr");
        const cJSON *sep = cJSON_GetObjectItem(root, "separation");
        const cJSON *sm = cJSON_GetObjectItem(root, "stereo_mode");
        const cJSON *rf = cJSON_GetObjectItem(root, "reduced_flashing");
        if (cJSON_IsBool(en)) {
            s_ctx->choreo->stereo_enabled = cJSON_IsTrue(en);
            s_ctx->config->stereo_enabled = s_ctx->choreo->stereo_enabled;
        }
        if (cJSON_IsBool(sw)) {
            s_ctx->choreo->swap_lr = cJSON_IsTrue(sw);
            s_ctx->config->swap_lr = s_ctx->choreo->swap_lr;
        }
        if (cJSON_IsNumber(sep)) {
            s_ctx->choreo->stereo_separation = (float)sep->valuedouble;
            s_ctx->config->stereo_separation = s_ctx->choreo->stereo_separation;
        }
        if (cJSON_IsNumber(sm) && sm->valueint >= 0 && sm->valueint <= 5) {
            s_ctx->choreo->stereo_mode = (vyra_stereo_mapping_mode_t)sm->valueint;
            s_ctx->config->stereo_mode = s_ctx->choreo->stereo_mode;
        }
        if (cJSON_IsBool(rf)) {
            s_ctx->choreo->reduced_flashing = cJSON_IsTrue(rf);
            s_ctx->config->reduced_flashing = s_ctx->choreo->reduced_flashing;
        }
        if (persist || cJSON_IsBool(en) || cJSON_IsBool(sw) || cJSON_IsNumber(sm) || cJSON_IsBool(rf)) {
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "calibration_start") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            vyra_cal_start(s_ctx->cal, &s_ctx->config->outputs[oid]);
        }
    } else if (strcmp(t, "calibration_length") == 0) {
        const cJSON *oid_item = cJSON_GetObjectItem(root, "output_id");
        if (cJSON_IsNumber(oid_item)) {
            int oid = oid_item->valueint;
            if (oid >= 0 && oid < VYRA_MAX_OUTPUTS && (!s_ctx->cal->active || s_ctx->cal->output_id != oid)) {
                vyra_cal_start(s_ctx->cal, &s_ctx->config->outputs[oid]);
            }
        }
        int px = cJSON_GetObjectItem(root, "pixel_count")->valueint;
        bool ep = cJSON_IsTrue(cJSON_GetObjectItem(root, "endpoint_marker"));
        vyra_cal_set_length(s_ctx->cal, (uint16_t)px, ep, (uint32_t)(esp_timer_get_time() / 1000LL));
    } else if (strcmp(t, "calibration_color") == 0) {
        const cJSON *oid_item = cJSON_GetObjectItem(root, "output_id");
        if (cJSON_IsNumber(oid_item)) {
            int oid = oid_item->valueint;
            if (oid >= 0 && oid < VYRA_MAX_OUTPUTS && (!s_ctx->cal->active || s_ctx->cal->output_id != oid)) {
                vyra_cal_start(s_ctx->cal, &s_ctx->config->outputs[oid]);
            }
        }
        int r = cJSON_GetObjectItem(root, "r")->valueint;
        int g = cJSON_GetObjectItem(root, "g")->valueint;
        int b = cJSON_GetObjectItem(root, "b")->valueint;
        vyra_cal_set_color(s_ctx->cal, (uint8_t)r, (uint8_t)g, (uint8_t)b);
    } else if (strcmp(t, "set_color_order") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        int ord = cJSON_GetObjectItem(root, "color_order")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS && ord >= 0 && ord <= 5) {
            s_ctx->config->outputs[oid].color_order = (vyra_color_order_t)ord;
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "calibration_save") == 0) {
        int oid = s_ctx->cal->output_id;
        vyra_cal_save(s_ctx->cal, &s_ctx->config->outputs[oid]);
        vyra_config_save(s_ctx->config);
    } else if (strcmp(t, "calibration_cancel") == 0) {
        int oid = s_ctx->cal->output_id;
        vyra_cal_cancel(s_ctx->cal, &s_ctx->config->outputs[oid]);
    } else if (strcmp(t, "toggle_reverse") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            s_ctx->config->outputs[oid].reversed = !s_ctx->config->outputs[oid].reversed;
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_output_freq") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        int fz = cJSON_GetObjectItem(root, "freq_zone")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS && fz >= 0 && fz <= 3) {
            s_ctx->config->outputs[oid].freq_zone = (vyra_freq_zone_t)fz;
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_palette") == 0) {
        int p = cJSON_GetObjectItem(root, "palette")->valueint;
        if (p < 0) {
            s_ctx->choreo->auto_palette = true;
            s_ctx->config->palette_idx = 255;
        } else if (p < 10) {
            s_ctx->choreo->auto_palette = false;
            s_ctx->choreo->palette_idx = (uint8_t)p;
            s_ctx->config->palette_idx = (uint8_t)p;
        }
        vyra_config_save(s_ctx->config);
    } else if (strcmp(t, "set_static_color") == 0) {
        int r = cJSON_GetObjectItem(root, "r")->valueint;
        int g = cJSON_GetObjectItem(root, "g")->valueint;
        int b = cJSON_GetObjectItem(root, "b")->valueint;
        const cJSON *persist = cJSON_GetObjectItem(root, "persist");
        s_ctx->choreo->static_color = (vyra_rgb_t){(uint8_t)r, (uint8_t)g, (uint8_t)b};
        s_ctx->config->static_color = s_ctx->choreo->static_color;
        s_ctx->choreo->mode = VYRA_MODE_STATIC;
        s_ctx->config->operating_mode = VYRA_MODE_STATIC;
        if (!persist || cJSON_IsTrue(persist)) vyra_config_save(s_ctx->config);
    } else if (strcmp(t, "set_output_brightness") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        int br = cJSON_GetObjectItem(root, "brightness")->valueint;
        const cJSON *persist = cJSON_GetObjectItem(root, "persist");
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            if (br < 0) br = 0;
            if (br > 255) br = 255;
            s_ctx->config->outputs[oid].brightness = (uint8_t)br;
            if (!persist || cJSON_IsTrue(persist)) vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_output_star") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            const cJSON *st = cJSON_GetObjectItem(root, "is_star");
            const cJSON *arms = cJSON_GetObjectItem(root, "arms");
            if (cJSON_IsBool(st)) {
                s_ctx->config->outputs[oid].is_star = cJSON_IsTrue(st);
            }
            if (cJSON_IsArray(arms) && cJSON_GetArraySize(arms) == 5) {
                uint32_t sum = 0;
                for (int a = 0; a < 5; ++a) {
                    int v = cJSON_GetArrayItem(arms, a)->valueint;
                    if (v < 1) v = 1;
                    if (v > 180) v = 180;
                    s_ctx->config->outputs[oid].star_arms[a] = (uint16_t)v;
                    sum += (uint32_t)v;
                }
                if (s_ctx->config->outputs[oid].is_star) {
                    if (sum > VYRA_MAX_PIXELS_PER_OUT) sum = VYRA_MAX_PIXELS_PER_OUT;
                    s_ctx->config->outputs[oid].pixel_count = (uint16_t)sum;
                }
            }
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_output_solid") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            const cJSON *solid = cJSON_GetObjectItem(root, "solid");
            const cJSON *jr = cJSON_GetObjectItem(root, "r");
            const cJSON *jg = cJSON_GetObjectItem(root, "g");
            const cJSON *jb = cJSON_GetObjectItem(root, "b");
            const cJSON *persist = cJSON_GetObjectItem(root, "persist");
            if (cJSON_IsBool(solid)) {
                s_ctx->config->outputs[oid].solid_override = cJSON_IsTrue(solid);
            }
            if (cJSON_IsNumber(jr) && cJSON_IsNumber(jg) && cJSON_IsNumber(jb)) {
                s_ctx->config->outputs[oid].solid_color = (vyra_rgb_t){
                    (uint8_t)jr->valueint, (uint8_t)jg->valueint, (uint8_t)jb->valueint
                };
            }
            if (!persist || cJSON_IsTrue(persist)) vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_output_star") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            const cJSON *st = cJSON_GetObjectItem(root, "is_star");
            const cJSON *arms = cJSON_GetObjectItem(root, "arms");
            if (cJSON_IsBool(st)) {
                s_ctx->config->outputs[oid].is_star = cJSON_IsTrue(st);
            }
            if (cJSON_IsArray(arms) && cJSON_GetArraySize(arms) == 5) {
                uint32_t sum = 0;
                for (int a = 0; a < 5; ++a) {
                    int v = cJSON_GetArrayItem(arms, a)->valueint;
                    if (v < 1) v = 1;
                    if (v > 180) v = 180;
                    s_ctx->config->outputs[oid].star_arms[a] = (uint16_t)v;
                    sum += (uint32_t)v;
                }
                if (s_ctx->config->outputs[oid].is_star) {
                    if (sum > VYRA_MAX_PIXELS_PER_OUT) sum = VYRA_MAX_PIXELS_PER_OUT;
                    s_ctx->config->outputs[oid].pixel_count = (uint16_t)sum;
                }
            }
            vyra_config_save(s_ctx->config);
        }

    } else if (strcmp(t, "set_output_enabled") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        const cJSON *en = cJSON_GetObjectItem(root, "enabled");
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS && cJSON_IsBool(en)) {
            s_ctx->config->outputs[oid].enabled = cJSON_IsTrue(en);
            vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_output_px") == 0) {
        int oid = cJSON_GetObjectItem(root, "output_id")->valueint;
        int px = cJSON_GetObjectItem(root, "pixel_count")->valueint;
        if (oid >= 0 && oid < VYRA_MAX_OUTPUTS) {
            if (px < 1) px = 1;
            if (px > VYRA_MAX_PIXELS_PER_OUT) px = VYRA_MAX_PIXELS_PER_OUT;
            s_ctx->config->outputs[oid].pixel_count = (uint16_t)px;
            vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "set_anim_pattern") == 0) {
        const cJSON *pat = cJSON_GetObjectItem(root, "pattern");
        const cJSON *spd = cJSON_GetObjectItem(root, "speed");
        const cJSON *ar = cJSON_GetObjectItem(root, "audio_react");
        const cJSON *hs = cJSON_GetObjectItem(root, "hold_sec");
        const cJSON *persist_p = cJSON_GetObjectItem(root, "persist");
        if (cJSON_IsNumber(pat) && ((pat->valueint >= 0 && pat->valueint <= 22) || pat->valueint == 255 || pat->valueint < 0)) {
            uint8_t pval = (pat->valueint < 0) ? 255 : (uint8_t)pat->valueint;
            if (s_ctx->choreo->anim_pattern != pval) {
                s_ctx->choreo->prev_anim_pat = (s_ctx->choreo->anim_pattern == 255) ? s_ctx->choreo->auto_pat_idx : s_ctx->choreo->anim_pattern;
                s_ctx->choreo->pat_blend = 0.0f;
            }
            s_ctx->choreo->anim_pattern = pval;
            s_ctx->config->anim_pattern = pval;
            s_ctx->choreo->mode = VYRA_MODE_ANIMATED;
            s_ctx->config->operating_mode = VYRA_MODE_ANIMATED;
        }
        if (cJSON_IsNumber(spd)) {
            int sv = spd->valueint;
            if (sv < 5) sv = 5;
            if (sv > 200) sv = 200;
            s_ctx->choreo->anim_speed = (uint8_t)sv;
            s_ctx->config->anim_speed = (uint8_t)sv;
        }
        if (cJSON_IsBool(ar)) {
            s_ctx->choreo->anim_audio_react = cJSON_IsTrue(ar);
            s_ctx->config->anim_audio_react = s_ctx->choreo->anim_audio_react;
        }
        if (cJSON_IsNumber(hs)) {
            int hv = hs->valueint;
            if (hv < 3) hv = 3;
            if (hv > 60) hv = 60;
            s_ctx->choreo->pattern_hold_sec = (uint8_t)hv;
            s_ctx->config->pattern_hold_sec = (uint8_t)hv;
        }
        if (!persist_p || cJSON_IsTrue(persist_p)) vyra_config_save(s_ctx->config);
    } else if (strcmp(t, "set_intensity") == 0) {
        const cJSON *iv = cJSON_GetObjectItem(root, "intensity");
        const cJSON *persist_p = cJSON_GetObjectItem(root, "persist");
        if (cJSON_IsNumber(iv)) {
            int val = iv->valueint;
            if (val < 10) val = 10;
            if (val > 255) val = 255;
            s_ctx->config->intensity = (uint8_t)val;
            s_ctx->choreo->intensity = 0.20f + ((float)val / 255.0f) * 1.30f;
            if (!persist_p || cJSON_IsTrue(persist_p)) vyra_config_save(s_ctx->config);
        }
    } else if (strcmp(t, "save_preset") == 0) {
        const cJSON *sl = cJSON_GetObjectItem(root, "slot");
        if (cJSON_IsNumber(sl) && sl->valueint >= 0 && sl->valueint <= 3) {
            vyra_config_save_preset((uint8_t)sl->valueint, s_ctx->config);
        }
    } else if (strcmp(t, "load_preset") == 0) {
        const cJSON *sl = cJSON_GetObjectItem(root, "slot");
        if (cJSON_IsNumber(sl) && sl->valueint >= 0 && sl->valueint <= 3) {
            if (vyra_config_load_preset((uint8_t)sl->valueint, s_ctx->config) == ESP_OK) {
                s_ctx->choreo->mode = s_ctx->config->operating_mode;
                s_ctx->choreo->stereo_enabled = s_ctx->config->stereo_enabled;
                s_ctx->choreo->stereo_separation = s_ctx->config->stereo_separation;
                s_ctx->choreo->swap_lr = s_ctx->config->swap_lr;
                s_ctx->choreo->stereo_mode = s_ctx->config->stereo_mode;
                s_ctx->choreo->reduced_flashing = s_ctx->config->reduced_flashing;
                s_ctx->choreo->anim_pattern = s_ctx->config->anim_pattern;
                s_ctx->choreo->anim_speed = s_ctx->config->anim_speed;
                s_ctx->choreo->anim_audio_react = s_ctx->config->anim_audio_react;
                s_ctx->choreo->pattern_hold_sec = s_ctx->config->pattern_hold_sec;
                s_ctx->choreo->static_color = s_ctx->config->static_color;
                s_ctx->choreo->intensity = 0.20f + ((float)s_ctx->config->intensity / 255.0f) * 1.30f;
                if (s_ctx->config->palette_idx == 255) {
                    s_ctx->choreo->auto_palette = true;
                } else {
                    s_ctx->choreo->auto_palette = false;
                    s_ctx->choreo->palette_idx = s_ctx->config->palette_idx;
                }
            }
        }
    }
    cJSON_Delete(root);
}

static esp_err_t ws_handler(httpd_req_t *req) {
    if (req->method == HTTP_GET) {
        track_ws_fd(httpd_req_to_sockfd(req));
        return ESP_OK;
    }
    httpd_ws_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = HTTPD_WS_TYPE_TEXT;
    esp_err_t ret = httpd_ws_recv_frame(req, &frame, 0);
    if (ret != ESP_OK || frame.len == 0 || frame.len > 512) return ret;
    char buf[513];
    frame.payload = (uint8_t *)buf;
    ret = httpd_ws_recv_frame(req, &frame, frame.len);
    if (ret == ESP_OK) {
        buf[frame.len] = '\0';
        vyra_net_handle_command_json(buf);
    }
    return ret;
}

esp_err_t vyra_net_start(vyra_net_ctx_t *ctx) {
    s_ctx = ctx;
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    wifi_config_t ap_cfg = {
        .ap = {
            .ssid = "VYRA-Setup",
            .ssid_len = 10,
            .channel = 1,
            .password = "",
            .max_connection = 4,
            .authmode = WIFI_AUTH_OPEN
        }
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    httpd_config_t hcfg = HTTPD_DEFAULT_CONFIG();
    hcfg.stack_size = 8192;
    hcfg.lru_purge_enable = true;
    ESP_ERROR_CHECK(httpd_start(&s_server, &hcfg));

    httpd_uri_t uri_root = { .uri = "/", .method = HTTP_GET, .handler = root_get_handler };
    httpd_uri_t uri_dev = { .uri = "/api/device", .method = HTTP_GET, .handler = api_device_get };
    httpd_uri_t uri_st = { .uri = "/api/status", .method = HTTP_GET, .handler = api_status_get };
    httpd_uri_t uri_ws = { .uri = "/ws", .method = HTTP_GET, .handler = ws_handler, .is_websocket = true };
    httpd_register_uri_handler(s_server, &uri_root);
    httpd_register_uri_handler(s_server, &uri_dev);
    httpd_register_uri_handler(s_server, &uri_st);
    httpd_register_uri_handler(s_server, &uri_ws);

    ESP_LOGI(TAG, "SoftAP \"VYRA-Setup\" and local WebSocket UI started at http://192.168.4.1");
    return ESP_OK;
}

bool vyra_net_has_ws_clients(void) {
    for (int i = 0; i < 4; ++i) {
        if (s_ws_fds[i] >= 0) return true;
    }
    return false;
}

void vyra_net_broadcast_ws(const char *json_text, size_t len) {
    if (!s_server || !json_text || len == 0) return;
    httpd_ws_frame_t frame = {
        .final = true,
        .fragmented = false,
        .type = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)json_text,
        .len = len
    };
    for (int i = 0; i < 4; ++i) {
        if (s_ws_fds[i] >= 0) {
            if (httpd_ws_send_frame_async(s_server, s_ws_fds[i], &frame) != ESP_OK) {
                s_ws_fds[i] = -1;
            }
        }
    }
}
