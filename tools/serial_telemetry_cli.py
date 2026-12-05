"""CLI tool to inspect ESP32 Stage 1A USB serial JSON telemetry without GUI."""

from __future__ import annotations

import argparse
import json
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description="VYRA Core USB Serial Telemetry Monitor")
    parser.add_argument("--port", required=True, help="Serial port (e.g. COM3)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate")
    args = parser.parse_args()

    try:
        import serial  # type: ignore
    except ImportError:
        print("Install pyserial: pip install pyserial", file=sys.stderr)
        return 1

    with serial.Serial(args.port, baudrate=args.baud, timeout=0.5) as ser:
        print(f"Listening to VYRA Core on {args.port} @ {args.baud}...")
        while True:
            line = ser.readline().decode("utf-8", errors="ignore").strip()
            if not line:
                continue
            if line.startswith("{"):
                try:
                    d = json.loads(line)
                    if d.get("type") == "telemetry":
                        print(
                            f"L={d.get('left_rms', 0):.2f} R={d.get('right_rms', 0):.2f} "
                            f"Bal={d.get('balance', 0):+.2f} State={d.get('music_state')} "
                            f"BPM={d.get('bpm', 0):.1f} Clusters={d.get('active_clusters')} "
                            f"Heap={d.get('free_heap')}B"
                        )
                        continue
                except json.JSONDecodeError:
                    pass
            print(line)


if __name__ == "__main__":
    raise SystemExit(main())
