# Windows Setup & Simulation Guide (VYRA Studio)

## 1. Prerequisites
- **Windows 10 / 11** (64-bit)
- **Python 3.10 – 3.12** (installed from [python.org](https://www.python.org/downloads/) with "Add Python to PATH" checked)
- Optional (for firmware building): **ESP-IDF v5.2+** (Windows Installer)

> [!NOTE]
> Avoid using the Windows Store `python.exe` app execution alias if Python is not yet installed; install standard Python 3.11+ from python.org.

---

## 2. Install & Launch VYRA Studio

```powershell
cd f:\Vscc\VYRA\desktop
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install --upgrade pip
pip install -r requirements.txt
python -m vyra_studio
```

### Packaging as Standalone Windows Executable (Optional)
```powershell
cd f:\Vscc\VYRA\desktop
.\.venv\Scripts\Activate.ps1
pip install pyinstaller
pyinstaller vyra_studio.spec
```
The compiled binary will appear under `desktop\dist\VYRAStudio\`.

---

## 3. Running Automated Tests

From the repository root (`f:\Vscc\VYRA`):
```powershell
.\desktop\.venv\Scripts\Activate.ps1
pytest tests/ -v
```

---

## 4. Audio Sources in VYRA Studio (Stage 1B)

1. **Synthetic Stereo Test Signals** (Built-in, zero external hardware needed):
   - Left-only tone / pulse
   - Right-only tone / pulse
   - Equal stereo
   - Left -> Right and Right -> Left panning
   - Alternating L/R percussion pulses
   - Logarithmic frequency sweep (20 Hz – 10 kHz)
   - Sub-bass, Bass, Midrange, Treble test tones
   - Silence & sudden drop transitions
2. **WAV / MP3 File Playback**: Load local audio tracks directly for deterministic choreography validation.
3. **Windows System Audio (WASAPI Loopback)**: Captures Spotify, YouTube, VLC, or DAW audio playing on Windows via `PyAudioWPatch`.
4. **ESP32 Live Telemetry**: Connect an ESP32 running Stage 1A/1C firmware via USB COM port (`115200`/`921600` baud) or local Wi-Fi WebSocket (`ws://192.168.4.1/ws`) to mirror real phone Bluetooth A2DP audio inside VYRA Studio.
