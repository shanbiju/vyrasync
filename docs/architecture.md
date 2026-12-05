# VYRA Technical Architecture

## 1. System Overview

VYRA separates **audio acquisition**, **digital signal processing**, **music intelligence**, **dynamic cluster choreography**, **spatial mapping**, and **LED hardware output** into strict, decoupled stages connected by fixed-size data frames.

```mermaid
flowchart LR
    subgraph Acquisition
        BT["Bluetooth A2DP Sink (VYRA Core)"]
        AUX["AUX Stereo ADC (Stage 2)"]
        WIN["WASAPI / WAV / Synth (VYRA Studio)"]
    end

    subgraph DSP["VYRA DSP Engine (40-45 Hz)"]
        SEP["Stereo Separator (L/R PCM)"]
        FILT["DC Removal & Noise Gate"]
        RMS["L/R RMS, Peak & Balance"]
        FFT["512/1024-pt Hann FFT -> 16 Bands"]
        ONSET["Spectral Flux, Onset & BPM"]
    end

    subgraph Brain["VYRA Intelligence & Choreography"]
        STATE["Music State Machine (Hysteresis)"]
        PAL["Palette Engine (10 Palettes)"]
        CLUST["Cluster Pool (16 Preallocated)"]
        SPATIAL["Spatial Mapper (6 Stereo Modes)"]
    end

    subgraph Output["LED Hardware & Calibration"]
        CAL["Live Length Calibration"]
        RMT["RMT Dual Output (GPIO 18 & 19)"]
        VSTRIP["Virtual Strips (VYRA Studio)"]
    end

    Acquisition --> SEP --> FILT
    FILT --> RMS --> STATE
    FILT --> FFT --> ONSET --> STATE
    STATE --> PAL --> CLUST
    RMS --> SPATIAL --> CLUST
    CLUST --> CAL --> RMT
    CLUST --> VSTRIP
```

---

## 2. Dual-Core ESP32 Task Allocation (Target Architecture)

| Core | Tasks | Priority | Responsibilities |
| :--- | :--- | :--- | :--- |
| **Core 0** | BT Stack (`Bluedroid A2DP`), Wi-Fi, HTTP/WS Server, BLE, Serial Telemetry | Medium–High (Audio callback non-blocking) | Wireless reception, WebSocket/REST control, NVS persistence |
| **Core 1** | DSP Pipeline, Music Intelligence, Cluster Choreography, RMT Render | High (Real-time 30–60 FPS) | Audio analysis, beat/onset, cluster update, pixel buffer rendering |

### Memory Budget Rules (Original ESP32)
- **Zero heap allocation in real-time loops**: Audio ring buffer (`8192` stereo frames), FFT buffers (`512` floats), cluster pool (`16` structs), and pixel buffers (up to `900` RGB pixels per output when PSRAM available, `300` internal default) are preallocated.
- **DMA/RMT buffers**: Kept in internal DRAM (`MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA`).
- **PSRAM**: Detected at boot via `esp_psram_get_size()`. Avoid GPIO 16/17 on WROVER boards.

---

## 3. Stereo Spatial Audio Synchronization (`VYRA Spatial`)

Incoming stereo PCM samples `(L, R)` are never collapsed to mono before channel analysis:
- `left_rms = sqrt(mean(L^2))`, `right_rms = sqrt(mean(R^2))`
- `balance = (right_rms - left_rms) / (right_rms + left_rms + 1e-6)` in `[-1.0, +1.0]`
- When `max(left_rms, right_rms) < noise_floor`, balance smoothly decays toward `0.0` with hysteresis to prevent jitter in silence.
- **Mapping Modes**:
  1. `DUAL_OUTPUT_SPLIT`: Left audio drives Output 1, Right audio drives Output 2.
  2. `SINGLE_STRIP_ZONES`: Output 1 split into `[0.0..0.5]` Left and `[0.5..1.0]` Right.
  3. `BOTH_STRIPS_ZONED`: Each output independently split into Left and Right halves.
  4. `CUSTOM_GEOMETRY`: Uses `room_layout` normalized `(x, y)` coordinates (`x < 0.5` = Left, `x >= 0.5` = Right).
  5. `COMBINED_MONO`: Uses `max(left_rms, right_rms)` / energy sum (no phase-cancellation mono downmix).
  6. `AUTO_CHOREOGRAPHY`: Dynamically blends stereo panning and symmetrical/alternating bursts based on detected stereo movement.

---

## 4. Dynamic Lighting Cluster Engine (`VYRA Engine`)

Rather than painting all LEDs with a uniform rainbow or VU bar, VYRA renders a pool of independent `VyraCluster` instances onto a normalized `[0.0, 1.0]` canvas per output:
- Each cluster has `position`, `width`, `velocity`, `brightness`, `color`, `attack_ms`, `release_ms`, `lifetime_ms`, `frequency_band`, `stereo_affinity` (`-1..+1`), and `blend_mode` (`ADD`, `MAX`, `ALPHA`).
- **Dark Gaps**: Background defaults to `#000000` (or dim ambient floor), making dark unlit spaces between clusters an intentional part of concert choreography.
- **Length-Independent Rendering**: `start_px = floor(pos * pixel_count)`, `width_px = max(1, round(width * pixel_count))` with anti-aliased sub-pixel edges so 30 px, 150 px, and 600 px strips look proportionally cohesive.

---

## 5. Live Strip Length Calibration

Addressable LED strips (WS2812B/WS2815) have one-way data lines and cannot report pixel counts electronically. VYRA implements **visual assisted calibration**:
1. Entering calibration pauses normal choreography on the target output (other outputs continue).
2. Slider updates are rate-limited to `25 Hz` (40 ms minimum interval) and **never write to NVS flash** while sliding.
3. Pixels `[0 .. target-2]` illuminate in the chosen test colour (default Green `#22C55E`), pixel `target-1` glows Red (`#EF4444`) as an endpoint marker, and pixels `[target .. max_buffer-1]` are explicitly sent as black (`#000000`) so decreasing the slider clears previously lit LEDs.
4. Only clicking **Save** commits `pixel_count` to NVS; **Cancel** restores the previous configuration.
