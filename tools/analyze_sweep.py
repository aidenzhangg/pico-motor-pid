#!/usr/bin/env python3
"""Power sweep: how fast does the motor turn at each power level, with no load?

Takes one log (CSV: time_ms,setpoint,measured,output) in which the power was
raised in steps with the `duty` command, each held for more than a second.
For each step it averages the last --tail-ms, when the speed has settled.

It plots speed against power (docs/img/duty_sweep.png) and writes the
"Max no-load speed" row of the README, but only if the log reaches 100 % power.
With --target it also works out the fixed power that gives that speed.

Example:
    python tools/analyze_sweep.py data/<sweep>.csv --target 120
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_load import data_cell  # noqa: E402
from analyze_step import README, REPO_ROOT, is_synthetic, load_csv, update_readme  # noqa: E402

IMG = REPO_ROOT / "docs" / "img" / "duty_sweep.png"
ROW = "Max no-load speed (RPM)"


def sweep(path: Path, tail_ms: float) -> tuple[np.ndarray, np.ndarray]:
    df = load_csv(path)
    t, rpm, duty = (df[c].to_numpy(float) for c in ("time_ms", "measured", "output"))
    edges = np.nonzero(np.diff(duty))[0] + 1
    levels, speeds = [], []
    for k in np.split(np.arange(t.size), edges):
        if duty[k[0]] <= 0 or t[k[-1]] - t[k[0]] < tail_ms:
            continue
        levels.append(duty[k[0]])
        speeds.append(rpm[k][t[k] > t[k[-1]] - tail_ms].mean())
    if len(levels) < 2 or np.any(np.diff(levels) <= 0):
        sys.exit("expected at least two power steps, going up")
    return np.array(levels), np.array(speeds)


def plot(levels: np.ndarray, speeds: np.ndarray, out: Path) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, ax = plt.subplots(figsize=(8, 4.5))
    ax.plot(levels * 100, speeds, marker="o")
    ax.set_xlabel("motor power (% duty)")
    ax.set_ylabel("speed (RPM)")
    ax.set_title("Speed at each power level, no load")
    ax.set_xlim(0, 105)
    ax.set_ylim(bottom=0)
    ax.grid(True, alpha=0.3)
    out.parent.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(out, dpi=150)
    print(f"Saved plot to {out}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", type=Path)
    ap.add_argument("--tail-ms", type=float, default=800, help="settled part of each step (default 800)")
    ap.add_argument("--target", type=float, help="print the fixed power that gives this RPM")
    ap.add_argument("--out", type=Path, default=IMG)
    ap.add_argument("--readme", type=Path, default=README)
    ap.add_argument("--no-readme", action="store_true", help="print and plot only")
    args = ap.parse_args()

    levels, speeds = sweep(args.csv, args.tail_ms)
    for d, s in zip(levels, speeds):
        print(f"  {d * 100:5.1f} %  {s:6.1f} RPM")
    if args.target is not None:
        if not speeds[0] <= args.target <= speeds[-1]:
            sys.exit(f"{args.target} RPM is outside the measured range")
        print(f"{args.target:g} RPM needs a duty of about {np.interp(args.target, speeds, levels):.3f}")
    plot(levels, speeds, args.out)

    if args.no_readme:
        return 0
    if is_synthetic(args.csv):
        print("Not writing the README: the file is marked SYNTHETIC.")
        return 2
    if levels[-1] < 0.999:
        print("Not writing the README: the log never reaches 100 % power.")
        return 0
    update_readme(args.readme, {ROW: (f"{speeds[-1]:.0f}", data_cell([args.csv], args.readme))})
    print(f"README: {ROW} = {speeds[-1]:.0f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
