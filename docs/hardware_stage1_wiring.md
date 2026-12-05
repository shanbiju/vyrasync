# Stage 1 Hardware & Wiring Guide

## Stage 1A — Zero Additional Hardware
Required items:
- Original **ESP32** development board (ESP32-WROOM-32 or ESP32-WROVER; **not** S3/C3/C6)
- USB **data** cable (verify it is not charge-only)
- Windows PC + Android Smartphone (e.g., Samsung Galaxy S10+ for optional Dual Audio testing)

### Verification Steps (Stage 1A)
1. Flash `firmware/` using ESP-IDF (`idf.py set-target esp32; idf.py build; idf.py -p COMx flash monitor`).
2. Confirm serial log prints chip model, flash size, PSRAM status, and `BT A2DP Sink started as "VYRA Core"`.
3. On your smartphone, scan Bluetooth devices, pair with **VYRA Core**, and play a stereo test track (Left/Right channel test).
4. Observe USB serial telemetry or connect **VYRA Studio** to the ESP32 COM port to inspect L/R RMS, stereo balance, FFT bands, and virtual strip lighting.

---

## Stage 1C — Minimal Physical LED Prototype (10–30 WS2812B Pixels)

> [!CAUTION]
> **NEVER** power a WS2812B LED strip from the ESP32 `5V`/`VIN` pin or GPIO pins, and **NEVER** route high LED power through an ordinary solderless breadboard. Even 30 pixels at full white can draw ~1.8 A!

### Bill of Materials (Stage 1C)
- 1× Original ESP32 DevKit
- 1× 30-pixel WS2812B 5V addressable strip (can be cut into two 15-pixel strips for dual-output testing)
- 1× Regulated **5V DC power supply** (≥ 3 A for 30 px prototype, with fuse protection)
- 1× **74AHCT125** quad bus buffer (converts ESP32 3.3V GPIO logic to clean 5V WS2812B data)
- 2× **330 Ω – 470 Ω** series data resistors (one per LED output)
- 1× **1000 µF (≥ 10V)** electrolytic decoupling capacitor across the 5V LED supply rails
- 22–20 AWG hookup wire for 5V/GND power rails

### Pinout & Wiring

| ESP32 Pin | Function | Level Shifter (74AHCT125) | LED Strip Connection |
| :--- | :--- | :--- | :--- |
| `GPIO 18` | LED Output 1 Data | `1A` -> `1Y` (with `1OE` tied to GND) | 330–470 Ω resistor -> Strip 1 `DIN` |
| `GPIO 19` | LED Output 2 Data | `2A` -> `2Y` (with `2OE` tied to GND) | 330–470 Ω resistor -> Strip 2 `DIN` |
| `GND` | Common Ground | `GND` + unused `OE` pins tied appropriately | 5V PSU `-` and Strip `GND` |
| *(PSU 5V)* | Power Rail | `VCC` (5V) + 0.1 µF ceramic bypass cap | 1000 µF cap `+` -> Strip `5V` |

### Note on GPIO 16 & GPIO 17
Do **not** use `GPIO 16` or `GPIO 17` on WROVER modules; they are connected to internal SPI PSRAM.
