# VYRA Development Roadmap

## Stage 1A — Zero Additional Hardware (ESP32 + USB + PC + Phone)
- [x] Monorepo initialization, schemas, and architecture docs
- [x] ESP32 chip, flash, PSRAM, heap, and task diagnostics
- [x] Bluetooth Classic A2DP Sink (`VYRA Core`, configurable name, auto-reconnect)
- [x] Decoded stereo PCM capture, L/R separation, RMS/peak/balance, 16-band FFT
- [x] USB serial JSON telemetry streaming for VYRA Studio
- [ ] Physical ESP32 board flash & smartphone A2DP pairing verification

## Stage 1B — Windows Software Simulation (VYRA Studio)
- [x] Core portable DSP engine (L/R RMS, noise gate, adaptive gain, 512/1024-pt FFT, 16 bands, spectral flux, onset, BPM)
- [x] Rule-based music intelligence engine (silence, calm, energy levels, buildup/drop/breakdown, hysteresis)
- [x] Dynamic cluster choreography engine (preallocated pool, variable dark gaps, attack/release, stereo affinity)
- [x] Stereo spatial mapper (6 mapping modes, normalized coordinates, room layout presets)
- [x] Synthetic stereo test signal generator (L-only, R-only, panning, alternating pulses, sweeps, bass/mid/treble)
- [x] PySide6 dark UI (`#0B0B12` / `#A855F7` / `#22D3EE` / `#F5F5FA`) with virtual strips, live length calibration, spectrum, waveform, cluster inspector, and ESP32 serial/Wi-Fi telemetry client
- [x] WASAPI loopback / system audio capture & WAV/MP3 playback pipeline

## Stage 1C — Minimal Physical LED Prototype (10–30 WS2812B Pixels)
- [x] RMT LED hardware driver for dual independent outputs (`GPIO 18`, `GPIO 19`)
- [x] Colour order (`GRB`/`RGB`/etc.), gamma correction, direction reversal, current/brightness limiter
- [x] Live length calibration controller with red endpoint marker, black-pixel clearing & NVS persistence
- [x] Wi-Fi SoftAP (`VYRA-Setup`) / STA + lightweight dark local HTTP + WebSocket interface (`webapp/`)
- [ ] Physical 30-pixel WS2812B wiring, BT/Wi-Fi coexistence & live calibration verification

## Stage 2 — Audio Hardware Integration
- [ ] PCM5102A stereo I2S DAC output (`GPIO 21/22/25`)
- [ ] PCM1808 stereo I2S ADC input (`GPIO 26/27/34` + validated MCLK)
- [ ] Mode A (BT -> AUX Out), Mode B (AUX In -> ADC + analogue bypass), Mode C (Dual Audio docs), Mode D (Lighting-only)

## Stage 3 — Full-Length LED Prototype
- [ ] Dual 5-metre strips (600–900 WS2815/WS2812B pixels)
- [ ] Power injection, fuse protection, thermal & 24-hour endurance testing

## Stage 4 — Android Application (VYRA Sync)
- [ ] Flutter Android application (controller discovery, live calibration, room layout, palettes, OTA, backup/restore)

## Stage 5 — Production Hardware
- [ ] Custom 4-layer KiCad PCB
- [ ] Fusion 360 compact ventilated enclosure
- [ ] Production test jig, firmware recovery & installation manual
