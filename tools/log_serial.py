#!/usr/bin/env python3
"""Log CSV samples streamed by the Pico over USB serial into data/.

The firmware prints a header `time_ms,setpoint,measured,output` followed by one
line per sample. Lines starting with '#' (status/help) are echoed to the
terminal but not saved. Anything else that doesn't parse as 4 numbers is
counted as a bad line and skipped.

Examples:
    python tools/log_serial.py --list
    python tools/log_serial.py --port COM5 --duration 5 --send "log on" --send "speed 120"
    python tools/log_serial.py --port COM5 --name speed_step_pi --send "log on"   (Ctrl+C to stop)
    python tools/log_serial.py --port COM5 --name enc_raw --raw --duration 5 --send "duty 0.1" --send "log raw"
"""

from __future__ import annotations

import argparse
import csv
import sys
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover
    sys.exit("pyserial is missing: pip install -r tools/requirements.txt")

COLUMNS = ["time_ms", "setpoint", "measured", "output"]
RAW_COLUMNS = ["time_us", "count"]
REPO_ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = REPO_ROOT / "data"


def parse_row(line: str, n_columns: int = len(COLUMNS)) -> list[float] | None:
    """Return the numbers in a valid data line, else None."""
    parts = [p.strip() for p in line.split(",")]
    if len(parts) != n_columns:
        return None
    try:
        return [float(p) for p in parts]
    except ValueError:
        return None


def default_out_path(name: str | None) -> Path:
    stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    stem = f"{stamp}_{name}" if name else stamp
    return DATA_DIR / f"{stem}.csv"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port, e.g. COM5 or /dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=115200, help="ignored by USB CDC but required by pyserial")
    ap.add_argument("--out", type=Path, help="output CSV path (default: data/<timestamp>[_name].csv)")
    ap.add_argument("--name", help="short label added to the default file name")
    ap.add_argument("--duration", type=float, help="stop after this many seconds (default: until Ctrl+C)")
    ap.add_argument("--send", action="append", default=[], metavar="CMD",
                    help="command to send after opening the port (repeatable, sent in order)")
    ap.add_argument("--stop-cmd", default="log off",
                    help="command sent when logging ends (default: 'log off'; '' to disable)")
    ap.add_argument("--raw", action="store_true",
                    help="save the encoder log from 'log raw' (time_us,count) instead")
    ap.add_argument("--list", action="store_true", help="list serial ports and exit")
    args = ap.parse_args()

    if args.list:
        ports = list(list_ports.comports())
        if not ports:
            print("No serial ports found. Is the Pico plugged in and running firmware with USB stdio?")
        for p in ports:
            print(f"{p.device:12s} {p.description}")
        return 0

    if not args.port:
        ap.error("--port is required (use --list to find it)")

    out_path: Path = args.out or default_out_path(args.name)
    out_path.parent.mkdir(parents=True, exist_ok=True)

    columns = RAW_COLUMNS if args.raw else COLUMNS
    rows = 0
    bad = 0
    with serial.Serial(args.port, args.baud, timeout=0.1) as ser, \
            open(out_path, "w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(columns)
        ser.reset_input_buffer()

        for cmd in args.send:
            ser.write((cmd.strip() + "\n").encode("ascii"))
            print(f"> {cmd}")
            time.sleep(0.05)

        print(f"Logging to {out_path} (Ctrl+C to stop)")
        t_start = time.monotonic()
        try:
            while args.duration is None or time.monotonic() - t_start < args.duration:
                raw = ser.readline()
                if not raw:
                    continue
                line = raw.decode("utf-8", errors="replace").strip()
                if not line:
                    continue
                if line.startswith("#"):
                    print(line)
                    continue
                if line.replace(" ", "") == ",".join(columns):
                    continue  # firmware header
                values = parse_row(line, len(columns))
                if values is None:
                    bad += 1
                    continue
                writer.writerow([f"{v:.10g}" for v in values])
                rows += 1
                if rows % 500 == 0:
                    print(f"  {rows} rows")
        except KeyboardInterrupt:
            print()
        finally:
            if args.stop_cmd:
                ser.write((args.stop_cmd + "\n").encode("ascii"))

    print(f"Saved {rows} rows to {out_path} ({bad} unparseable lines skipped)")
    if rows == 0:
        print("No data rows received. Did you send 'log on'? Is the firmware printing CSV?")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
