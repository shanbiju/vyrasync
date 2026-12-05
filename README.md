# VYRA — Visual Rhythm & Audio

> **Feel Every Frequency.**

**VYRA** is an independent, offline-first, intelligent stereo music-reactive LED lighting controller and simulation ecosystem designed to behave like an automated concert lighting technician rather than a conventional RGB visualizer.

---

## Product Ecosystem

| Product | Purpose |
| :--- | :--- |
| **VYRA Core** | Main standalone ESP32 intelligent lighting controller |
| **VYRA Studio** | Windows development, audio DSP analysis, and lighting simulation software |
| **VYRA Sync** | Android (and future iOS) local control application (Flutter) |
| **VYRA Engine** | Real-time DSP, music intelligence, and dynamic cluster choreography firmware |
| **VYRA Spatial** | Stereo spatial audio-to-light mapping technology |
| **VYRA Pro** | Future advanced multi-output controller |
| **VYRA Mini** | Future compact affordable controller |

---

## Brand Identity & Design System

| Token | Hex | Role |
| :--- | :--- | :--- |
| **Midnight Black** | `#0B0B12` | Primary dark surface |
| **Electric Violet** | `#A855F7` | Primary accent & high-energy highlight |
| **Neon Cyan** | `#22D3EE` | Secondary accent & telemetry/spatial highlight |
| **Ice White** | `#F5F5FA` | Primary typography & endpoint clarity |

- **Project Name**: VYRA (`vyra`)
- **Development Version**: `VYRA v0.1`
- **Bluetooth Device Name**: `VYRA Core`
- **Wi-Fi Setup Network**: `VYRA-Setup`

---

## Core Capabilities

- **Zero-Cloud, Offline-First**: No mandatory internet connection, cloud processing, account, or subscription.
- **Stereo Spatial Lighting (VYRA Spatial)**: Preserves left and right PCM channels (`balance = (R - L) / (R + L + eps)`) for true left/right zone activation, stereo panning movement, alternating percussion clusters, and multi-strip choreography.
- **Dynamic Lighting Cluster Engine (VYRA Engine)**: Preallocated cluster pool supporting arbitrary positions, variable illuminated widths, intentional dark gaps, attack/release envelopes, merging/splitting, and independent cluster brightness.
- **Live LED Strip Length Calibration**: Progressive visual pixel slider with red endpoint marker, instant excess-pixel clearing, RGB/direction tests, and explicit NVS persistence.
- **Automatic Strip Length Scaling**: Normalized `0.0–1.0` coordinates automatically adapt choreography across arbitrary pixel counts and densities.
- **Multi-Stage Audio Support**:
  - **Mode A**: Phone -> Bluetooth A2DP (`VYRA Core`) -> ESP32 -> I2S DAC -> AUX Speaker
  - **Mode B**: AUX Input -> Stereo ADC + buffered AUX bypass
  - **Mode C**: Optional Smartphone Dual Bluetooth Audio (e.g., Samsung Galaxy Dual Audio)
  - **Mode D**: Lighting-only mode via Bluetooth or AUX
- **Dual Physical Outputs & Room Geometry**: Independent WS2812B/WS2815 RMT outputs (GPIO 18 & GPIO 19) with virtual segments, TV/U-wall/perimeter presets, and reduced-flashing safety controls.

---

## Repository Structure

```text
vyra/
├── firmware/           # ESP-IDF C/C++ firmware (VYRA Core / VYRA Engine)
├── desktop/            # Windows VYRA Studio (Python / PySide6 / NumPy / SciPy)
├── webapp/             # Lightweight dark local WebSocket UI served by ESP32
├── mobile/             # VYRA Sync Flutter Android application (Stage 4 scaffold)
├── shared/             # Cross-platform JSON schemas, protocol specs & canonical models
├── simulator/          # Portable reference engine & deterministic test fixtures
├── hardware/           # Stage 1C wiring guides, future KiCad PCB & Fusion 360 enclosure
├── tests/              # Automated unit, DSP, stereo, cluster & calibration tests
├── tools/              # Telemetry monitor, fixture generator & build helpers
├── docs/               # Architecture, API reference, setup & wiring documentation
└── examples/           # Sample configurations, room layouts & palette presets
```

---

## Quick Start (Stage 1)

### 1. Run VYRA Studio (Windows Simulation)
See [docs/windows_setup.md](docs/windows_setup.md) for full instructions.
```powershell
cd desktop
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install -r requirements.txt
python -m vyra_studio
```

### 2. Run Automated Tests
```powershell
pytest tests/
```

### 3. Build & Flash ESP32 Firmware (Stage 1A / 1C)
Requires ESP-IDF v5.x (original ESP32 target for native Bluetooth Classic A2DP):
```powershell
cd firmware
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

---

## Documentation Index

- [Architecture Overview](docs/architecture.md)
- [REST & WebSocket API Reference](docs/api_reference.md)
- [Windows Setup & Simulation Guide](docs/windows_setup.md)
- [Stage 1 Hardware & Wiring Guide](docs/hardware_stage1_wiring.md)
- [Phased Roadmap](ROADMAP.md)
- [Development Status](DEVELOPMENT_STATUS.md)
- [Agent Guidelines](AGENTS.md)
