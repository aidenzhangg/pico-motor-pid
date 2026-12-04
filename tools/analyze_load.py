#!/usr/bin/env python3
"""Load test: how much does speed drop under load, and how fast does PI recover?

Takes two logged runs at the same target speed (CSV: time_ms,setpoint,measured,output):
  --open : open loop, a fixed PWM duty that gives the target RPM with no load
  --pi   : PI speed control at the same target
In each run the motor is at steady speed, then the same load is applied (the
spool lifts the same mass from the same starting position).

For each run it finds the moment the load is applied and reports:
  - baseline speed : median speed in the --baseline-ms before the load
  - max dip        : (baseline - lowest speed after the load) / baseline
  - speed drop     : (baseline - mean speed in the final --tail-ms) / baseline
  - recovery time  : time from the load until the speed (smoothed with a
                     --smooth-ms moving average, so sample noise doesn't count)
                     is back within 2 % of the baseline and stays there. Open
                     loop normally never recovers.

It plots both runs on one graph, aligned at the load (docs/img/load_test.png),
and writes the four "Load test" rows of the README results table.

Load detection: the first sample after the baseline window where the speed
falls below baseline - max(4 x noise, 3 % of baseline). Override it with
--open-load-ms / --pi-load-ms if your log marks the load time some other way.

Examples:
    python tools/analyze_load.py --open data/load_open.csv --pi data/load_pi.csv
    python tools/analyze_load.py --open data/load_open.csv --pi data/load_pi.csv --no-readme
"""

from __future__ import annotations

import argparse
import math
import sys
from dataclasses import dataclass
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_step import NO_DATA, README, REPO_ROOT, TBD, is_synthetic, load_csv, update_readme  # noqa: E402

IMG = REPO_ROOT / "docs" / "img" / "load_test.png"
BAND = 0.02

ROWS = {
    "open_drop": "Load test: speed drop, open loop",
    "pi_drop": "Load test: speed drop, PI",
    "pi_dip": "Load test: max dip, PI",
    "pi_recovery": "Load test: PI recovery time (2%)",
}


@dataclass
class LoadStats:
    t_load_s: float
    baseline: float
    min_speed: float
    final: float
    dip_pct: float
    drop_pct: float
    recovery_s: float  # nan = never recovered


def find_load(t: np.ndarray, y: np.ndarray, baseline_s: float, load_ms: float | None) -> int:
    if load_ms is not None:
        idx = np.nonzero(t >= load_ms / 1000.0)[0]
        if not idx.size:
            sys.exit(f"--load-ms {load_ms} is after the end of the log")
        return int(idx[0])
    first = np.nonzero(t >= t[0] + baseline_s)[0]
    if not first.size:
        sys.exit("log is shorter than the baseline window")
    k0 = int(first[0])
    base = y[:k0]
    b = float(np.median(base))
    thresh = max(4.0 * float(np.std(base)), 0.03 * abs(b))
    below = np.nonzero(y[k0:] < b - thresh)[0]
    if not below.size:
        sys.exit("no load found: the speed never dropped below the baseline. Use --*-load-ms.")
    return k0 + int(below[0])


def smooth(t: np.ndarray, y: np.ndarray, window_ms: float) -> np.ndarray:
    if window_ms <= 0 or t.size < 3:
        return y
    dt = float(np.median(np.diff(t)))
    n = max(1, int(round(window_ms / 1000.0 / dt)))
    if n == 1:
        return y
    kernel = np.ones(n) / n
    padded = np.pad(y, (n // 2, n - 1 - n // 2), mode="edge")
    return np.convolve(padded, kernel, mode="valid")


def analyze(path: Path, baseline_ms: float, tail_ms: float, load_ms: float | None,
            smooth_ms: float) -> tuple[LoadStats, np.ndarray, np.ndarray]:
    df = load_csv(path)
    t = df["time_ms"].to_numpy(float) / 1000.0
    y = df["measured"].to_numpy(float)
    k = find_load(t, y, baseline_ms / 1000.0, load_ms)
    t_load = float(t[k])

    pre = y[(t >= t_load - baseline_ms / 1000.0) & (t < t_load)]
    if pre.size < 5:
        sys.exit(f"{path}: fewer than 5 samples before the load; log longer before applying it")
    baseline = float(np.median(pre))
    after_t, after_y = t[k:] - t_load, y[k:]
    tail = after_y[after_t >= after_t[-1] - tail_ms / 1000.0]
    final = float(np.mean(tail))
    lo = float(np.min(after_y))

    ys = smooth(after_t, after_y, smooth_ms)
    outside = np.nonzero(np.abs(ys - baseline) > BAND * abs(baseline))[0]
    if outside.size == 0:
        rec = 0.0
    elif after_t[outside[-1]] >= after_t[-1] - tail_ms / 1000.0:
        rec = float("nan")  # still outside the band near the end: not recovered
    else:
        rec = float(after_t[outside[-1] + 1])

    pct = lambda v: (baseline - v) / baseline * 100.0 if baseline else float("nan")  # noqa: E731
    return LoadStats(t_load, baseline, lo, final, pct(lo), pct(final), rec), t - t_load, y


def show(label: str, path: Path, s: LoadStats) -> None:
    rec = "never (within the log)" if math.isnan(s.recovery_s) else f"{s.recovery_s * 1000:.0f} ms"
    print(f"{label}: {path}{'   [SYNTHETIC TEST DATA]' if is_synthetic(path) else ''}")
    print(f"  load at        {s.t_load_s:.3f} s")
    print(f"  baseline       {s.baseline:.1f}")
    print(f"  lowest         {s.min_speed:.1f}  (max dip {s.dip_pct:.1f} %)")
    print(f"  final          {s.final:.1f}  (speed drop {s.drop_pct:.1f} %)")
    print(f"  recovery (2%)  {rec}")


def plot(runs: list[tuple[str, np.ndarray, np.ndarray]], units: str, out: Path) -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, ax = plt.subplots(figsize=(8, 4.5))
    for label, t, y in runs:
        ax.plot(t * 1000.0, y, label=label, linewidth=1.2)
    ax.axvline(0, color="gray", linestyle="--", linewidth=1)
    ax.text(0, ax.get_ylim()[1], " load applied", va="top", color="gray")
    ax.set_xlabel("time from load (ms)")
    ax.set_ylabel(f"speed ({units})")
    ax.set_title("Load test: open loop vs PI")
    ax.grid(True, alpha=0.3)
    ax.legend()
    out.parent.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(out, dpi=150)
    print(f"Saved plot to {out}")


def data_cell(paths: list[Path], readme: Path) -> str:
    cells = []
    for p in paths:
        try:
            cells.append(f"[{p.name}]({p.resolve().relative_to(readme.resolve().parent).as_posix()})")
        except ValueError:
            cells.append(p.name)
    return ", ".join(cells)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--open", type=Path, required=True, help="open-loop run CSV")
    ap.add_argument("--pi", type=Path, required=True, help="PI run CSV")
    ap.add_argument("--open-load-ms", type=float, help="load time in the open-loop log (default: auto)")
    ap.add_argument("--pi-load-ms", type=float, help="load time in the PI log (default: auto)")
    ap.add_argument("--baseline-ms", type=float, default=500, help="steady window before the load (default 500)")
    ap.add_argument("--tail-ms", type=float, default=500, help="final window for the loaded speed (default 500)")
    ap.add_argument("--smooth-ms", type=float, default=20, help="moving average for the recovery check (default 20)")
    ap.add_argument("--units", default="RPM")
    ap.add_argument("--out", type=Path, default=IMG, help="plot file (default docs/img/load_test.png)")
    ap.add_argument("--readme", type=Path, default=README)
    ap.add_argument("--no-readme", action="store_true", help="print and plot only")
    ap.add_argument("--allow-synthetic", action="store_true", help="script testing only; run analyze_step.py --reset after")
    args = ap.parse_args()

    o, ot, oy = analyze(args.open, args.baseline_ms, args.tail_ms, args.open_load_ms, args.smooth_ms)
    p, pt, py = analyze(args.pi, args.baseline_ms, args.tail_ms, args.pi_load_ms, args.smooth_ms)
    show("Open loop", args.open, o)
    show("PI", args.pi, p)
    if abs(o.baseline - p.baseline) > 0.05 * max(abs(o.baseline), abs(p.baseline), 1e-9):
        print(f"\nWarning: the baselines differ by more than 5 % ({o.baseline:.1f} vs {p.baseline:.1f}). "
              "Run both at the same target speed for a fair comparison.")
    plot([("open loop", ot, oy), ("PI", pt, py)], args.units, args.out)

    if args.no_readme:
        return 0
    if (is_synthetic(args.open) or is_synthetic(args.pi)) and not args.allow_synthetic:
        print("\nNot writing the README: a file is marked SYNTHETIC. Stats must come from real data.")
        return 2

    cell = data_cell([args.open, args.pi], args.readme)
    rec = TBD if math.isnan(p.recovery_s) else f"{p.recovery_s * 1000:.0f} ms"
    updates = {
        ROWS["open_drop"]: (f"{o.drop_pct:.1f} % ({o.baseline:.0f} -> {o.final:.0f} {args.units})", cell),
        ROWS["pi_drop"]: (f"{p.drop_pct:.1f} % ({p.baseline:.0f} -> {p.final:.0f} {args.units})", cell),
        ROWS["pi_dip"]: (f"{p.dip_pct:.1f} %", cell),
        ROWS["pi_recovery"]: (rec, NO_DATA if rec == TBD else cell),
    }
    changed = update_readme(args.readme, updates)
    print(f"\nUpdated {len(changed)} rows in {args.readme}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
