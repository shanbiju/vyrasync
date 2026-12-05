# VYRA Local REST & WebSocket API Reference

Base URL (AP setup mode): `http://192.168.4.1` (SSID: `VYRA-Setup`)  
Base URL (LAN mode): `http://<esp32-local-ip>`  
WebSocket Endpoint: `ws://<host>/ws`

All control endpoints are strictly local-network only and require no cloud connectivity.

---

## REST Endpoints

### Device & Diagnostics
- `GET /api/device` — Returns chip model, revision, flash size, PSRAM size, firmware version (`VYRA v0.1`), Bluetooth device name (`VYRA Core`), and MAC address.
- `GET /api/status` — Returns power state, active mode, audio source, sample rate, FPS, Wi-Fi RSSI, and BT connection state.
- `GET /api/diagnostics` — Returns free internal heap, minimum free heap, PSRAM free, CPU0/CPU1 load estimate, task stack watermarks, and estimated LED current (mA).

### Configuration
- `GET /api/config` — Returns the active versioned JSON configuration (`shared/schemas/vyra_config.schema.json`).
- `POST /api/config` — Validates and applies partial or full JSON configuration; persists to NVS when `"persist": true`.

### Audio & Stereo Spatial
- `GET /api/audio/status` — Returns active audio source (`bluetooth`, `aux`, `synth`), sample rate, L/R RMS, peak, stereo balance, BPM, music state, and 16-band magnitudes.
- `POST /api/audio/source` — Body: `{"source": "bluetooth" | "aux" | "lighting_only"}`.
- `POST /api/audio/sync` — Body: `{"delay_ms": 0..500, "profile": "bluetooth" | "aux"}`.
- `POST /api/stereo/config` — Body: `{"enabled": true, "separation": 0.0..1.0, "swap_lr": false, "mapping_mode": 0..5, "smoothing": 0.0..1.0}`.

### LED Outputs & Effects
- `GET /api/led/outputs` — Returns configured outputs (GPIO, pixel count, chipset, color order, reversed, density, max current mA).
- `POST /api/led/config` — Updates output configuration and validates against hardware-safe limits.
- `POST /api/effects/select` — Body: `{"mode": "automatic" | "concert" | "vibe" | "rave" | "bass" | "spectrum" | "stereo" | "ambient" | "static" | "sleep", "intensity": 0.0..1.0, "reduced_flashing": false}`.
- `POST /api/brightness` — Body: `{"brightness": 0..255}`.
- `POST /api/palette` — Body: `{"palette": "cyberpunk" | "electronic" | "neon" | "concert" | "ocean" | "sunset" | "warm" | "minimal" | "purple_cyan" | "green_purple"}`.

### Live Strip Length Calibration
- `POST /api/calibration/start` — Body: `{"output_id": 0 | 1}`. Locks calibration mode on target output.
- `POST /api/calibration/length` — Body: `{"output_id": 0 | 1, "pixel_count": 1..900, "endpoint_marker": true}`. Rate-limited, RAM-only.
- `POST /api/calibration/color` — Body: `{"output_id": 0 | 1, "r": 0..255, "g": 0..255, "b": 0..255}`.
- `POST /api/calibration/pixel` — Body: `{"output_id": 0 | 1, "index": 0..899, "moving": false}`.
- `POST /api/calibration/save` — Commits calibrated pixel count & color order to NVS and resumes lighting.
- `POST /api/calibration/cancel` — Discards temporary calibration and restores previous NVS config.

---

## WebSocket Messages (`ws://<host>/ws`)

### Client -> Controller Commands
```json
{"type": "calibration_length", "output_id": 0, "pixel_count": 120, "endpoint_marker": true}
{"type": "set_brightness", "brightness": 180}
{"type": "set_stereo", "enabled": true, "separation": 0.85, "swap_lr": false}
{"type": "set_mode", "mode": "automatic"}
{"type": "set_power", "on": true}
```

### Controller -> Client Telemetry (~20–30 Hz)
```json
{
  "type": "telemetry",
  "ts_ms": 12450,
  "left_rms": 0.42,
  "right_rms": 0.18,
  "balance": -0.40,
  "bpm": 128.0,
  "beat": true,
  "onset": true,
  "music_state": "HIGH_ENERGY",
  "bands": [0.8, 0.7, 0.5, 0.4, 0.3, 0.3, 0.2, 0.2, 0.2, 0.1, 0.1, 0.1, 0.1, 0.05, 0.05, 0.02],
  "active_clusters": 5,
  "fps": 58.2,
  "free_heap": 142800
}
```
