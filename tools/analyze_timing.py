"""Work out the control loop's timing from two PulseView recordings of GP15.

GP15 is high while the control code runs, so:
    time from one rising edge to the next = loop period
    how long the pin stays high           = execution time

    python tools/analyze_timing.py --off data/<log off>.sr --on data/<log on>.sr

Fills the three "Control loop" rows in the README. Add --no-readme to only print.
The start of each recording is skipped (--skip-ms), because the logic analyzer can
lose blocks of samples there. Any gap that is left would still show up in max.
"""

import argparse
import re
import sys
import zipfile
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_step import README, update_readme  # noqa: E402

UNITS = {"GHz": 1e9, "MHz": 1e6, "kHz": 1e3, "Hz": 1.0}


def load(path: Path, channel: int) -> tuple[np.ndarray, float]:
    """One channel as 0/1 samples, and the sample rate in Hz."""
    with zipfile.ZipFile(path) as z:
        meta = z.read("metadata").decode()
        rate = re.search(r"samplerate=([\d.]+) ?(\w+)", meta)
        if not rate or "unitsize=1" not in meta:
            sys.exit(f"{path}: not an 8-channel PulseView recording")
        parts = [n for n in z.namelist() if re.fullmatch(r"logic-1-\d+", n)]
        parts.sort(key=lambda n: int(n.rsplit("-", 1)[1]))
        raw = np.frombuffer(b"".join(z.read(n) for n in parts), np.uint8)
    return (raw >> channel) & 1, float(rate[1]) * UNITS[rate[2]]


def measure(path: Path, channel: int, skip_ms: float) -> dict[str, float]:
    bits, rate = load(path, channel)
    edges = np.diff(bits[int(skip_ms / 1000 * rate):].astype(np.int8))
    rise, fall = np.flatnonzero(edges == 1), np.flatnonzero(edges == -1)
    if len(rise) < 3:
        sys.exit(f"{path}: no pulses on D{channel}")
    fall = fall[fall > rise[0]]
    n = min(len(rise), len(fall))
    period = np.diff(rise) / rate * 1e6
    width = (fall[:n] - rise[:n]) / rate * 1e6
    r = {"loops": len(period), "step": 1e6 / rate, "period": period.mean(),
         "jitter": period.max() - period.min(), "width": width.mean(), "width_max": width.max()}
    print(f"{path.name}: {r['loops']} loops, one sample = {r['step']:.3f} us")
    print(f"  period    {r['period']:.2f} us mean, {period.min():.3f} to {period.max():.3f}")
    print(f"  execution {r['width']:.2f} us mean, {width.min():.3f} to {width.max():.3f}")
    return r


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--off", type=Path, required=True, help="recording with logging off")
    ap.add_argument("--on", type=Path, required=True, help="recording with logging on")
    ap.add_argument("--channel", type=int, default=0, help="PulseView channel, 0 = D0 (default)")
    ap.add_argument("--skip-ms", type=float, default=50.0, help="skip the start of each recording (default 50)")
    ap.add_argument("--no-readme", action="store_true", help="print only")
    args = ap.parse_args()

    off = measure(args.off, args.channel, args.skip_ms)
    on = measure(args.on, args.channel, args.skip_ms)
    if args.no_readme:
        return 0
    cell = f"[off](data/{args.off.name}), [on](data/{args.on.name})"
    changed = update_readme(README, {
        "Control loop period (mean)": (f"{off['period']:.2f} µs", cell),
        "Control loop jitter, logging off / on": (f"{off['jitter']:.2f} / {on['jitter']:.2f} µs", cell),
        "Control code execution time, logging off / on": (
            f"{off['width']:.2f} / {on['width']:.1f} µs (longest {off['width_max']:.2f} / {on['width_max']:.1f})", cell),
    })
    print(f"Updated {len(changed)} rows in {README}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
