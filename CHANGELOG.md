# Changelog

## [0.1.1] - 2026-12-04 — Web UI Consolidation, Per-Pin Controls & Beat-Snapping Sync
### Added
- 10 colour palettes + Auto-from-music selector, full static colour picker, and 8 static colour swatches in `webapp/index.html` and ESP32 firmware.
- Independent per-pin (`D5` / `GPIO 5` and `D19` / `GPIO 19`) frequency zones (`Full`, `Bass`, `Vocals / Talk`, `Treble`), independent brightness (`0–255`), and per-pin solid colour override (`solid_override`, `solid_color`) persisted in NVS.
- Stereo Mapping Mode, Safe Flash (`reduced_flashing`), Endpoint Marker toggle, and Export/Import JSON config in `webapp/index.html`.
### Changed
- Removed Audio Status telemetry DOM updates from `webapp/index.html` to eliminate browser/Wi-Fi lag.
- Tuned `cluster_engine.c` for instant `0 ms` beat attack, `85 ms` release, immediate blackout on silence, and sectional L/C/R + Bass/Vocals choreography.
### Removed
- Removed the desktop Python app (`desktop/` and `launch_studio.bat`) after migrating controls to `webapp/index.html`.

## [0.1.0] - 2026-12-03 — Stage 1 Foundation (VYRA v0.1)
### Added
- Initialized VYRA monorepo (`firmware/`, `desktop/`, `webapp/`, `mobile/`, `shared/`, `simulator/`, `hardware/`, `tests/`, `tools/`, `docs/`, `examples/`).
- Defined shared JSON configuration, telemetry, calibration, and room layout schemas.
- Implemented portable Python/NumPy DSP pipeline, stereo spatial analyzer, rule-based music intelligence engine, and dynamic cluster choreography engine.
- Built **VYRA Studio** (`desktop/`) with PySide6 Midnight Black / Electric Violet / Neon Cyan UI, synthetic stereo signal generator, WAV/MP3 + WASAPI loopback input, virtual LED strips, room geometry preview, live length calibration simulator, and ESP32 serial/WebSocket telemetry integration.
- Built modular **ESP-IDF** firmware (`firmware/`) targeting original ESP32: chip/PSRAM diagnostics, Bluetooth Classic A2DP sink (`VYRA Core`), stereo PCM & FFT DSP, cluster choreography, dual-output RMT WS2812B driver (GPIO 18/19), physical live length calibration, NVS persistence, Wi-Fi (`VYRA-Setup`), REST + WebSocket API, and embedded dark web interface (`webapp/`).
- Added comprehensive `pytest` test suite covering DSP accuracy, stereo balance, cluster lifecycle, normalized scaling, calibration edge cases, and schema validation.
