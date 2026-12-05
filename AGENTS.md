# AGENTS.md — Permanent VYRA Development Instructions

These rules govern all human and AI-assisted development across the `vyra` repository.

## 1. Architectural Integrity
- **Independent Product**: VYRA is an independent codebase. Use WLED/WLED-MM strictly as conceptual references (e.g., RMT timing concepts, pixel mapping abstractions, brightness limiting). Never copy WLED source files or fork WLED.
- **No Cloud Dependencies**: All audio DSP, music intelligence, lighting choreography, and device control must operate 100% locally offline.
- **Clean Module Boundaries**: Keep audio acquisition, DSP analysis, music intelligence, cluster choreography, spatial mapping, and LED hardware output decoupled via well-defined structs/schemas (`shared/`).

## 2. Hardware & Silicon Rules
- **Stage 1 Target**: Original **ESP32 (WROOM / WROVER)** only (`idf.py set-target esp32`). Do NOT switch Stage 1 to ESP32-S3, C3, or C6, which lack native Bluetooth Classic A2DP.
- **GPIO Safety**:
  - Initial LED Output 1: `GPIO 18`
  - Initial LED Output 2: `GPIO 19`
  - Avoid `GPIO 16` and `GPIO 17` on WROVER boards (reserved for PSRAM).
  - Never power LED strips from ESP32 pins or an ordinary breadboard. Always use a regulated 5V supply, 74AHCT125 level shifter, 330–470 Ω data resistor, and 1000 µF decoupling capacitor.
- **Real-Time Memory Rules (ESP32)**:
  - Preallocate audio PCM ring buffers, FFT scratch arrays, LED pixel buffers, and the cluster pool at startup/config change.
  - Zero dynamic heap allocation inside audio callbacks (`a2dp_data_cb`) or render loops.
  - Keep DMA-capable/RMT buffers in internal RAM, not PSRAM.

## 3. Core Algorithmic Requirements
- **Preserve Stereo Information**: Never permanently downmix incoming stereo audio to mono before analysis. Compute independent L/R RMS, peak, balance `(R - L) / (R + L + eps)`, and stereo panning/onset.
- **Normalized Coordinates**: Express all choreography positions and widths in normalized `0.0–1.0` strip coordinates so effects scale automatically across arbitrary strip lengths and densities.
- **Dynamic Clusters & Dark Gaps**: Clusters must support variable positions, widths, lifetimes, attack/release envelopes, and intentional dark gaps.
- **Live Strip Length Calibration**: Calibration sliders must progressively illuminate pixels, clear excess pixels on decrease, rate-limit updates (~20–30 Hz), avoid flash writes during dragging, and persist to NVS only on explicit save.

## 4. Verification & Reporting Honesty
- Never claim physical hardware tests passed without actual hardware measurements.
- Never claim builds or test suites succeeded unless they were executed after the final edit and observed to pass.
- Clearly distinguish software simulation results from physical ESP32 hardware validation.
- Keep `DEVELOPMENT_STATUS.md` and `CHANGELOG.md` updated at every milestone.
