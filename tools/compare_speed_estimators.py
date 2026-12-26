#!/usr/bin/env python3
"""Compare speed estimates from the same encoder trace using different windows.

The firmware estimates speed by counting encoder edges over a time window. A
short window (1 ms) reacts fast but jumps around at low RPM, because only a few
counts arrive per window. A longer window is smoother but notices a speed
change later. This script measures both effects on one real recording so you
can choose the window for the controller from data.

Input CSV: a raw encoder log, one row per control tick (1 kHz):
    time_us,count          (cumulative encoder count, signed)
Lines starting with '#' are ignored.

For each window W it reports:
  - resolution : the smallest speed step W can show = 60 / (counts_per_rev x W)
  - noise      : standard deviation of the estimate while the speed is steady
                 (the --steady window, best recorded at low RPM)
  - lag        : how much further behind the real speed it runs than the 1 ms
                 estimate (needs a duty step inside the log, --step window)

Examples:
    python tools/compare_speed_estimators.py data/enc_raw.csv --cpr 1400 --steady 0.5 2.5 --step 2.5 4.0
    python tools/compare_speed_estimators.py data/enc_raw.csv --cpr 1400 --steady 0.5 2.5 --chosen 10

--chosen W writes two README rows (1 ms vs your chosen window). Without it,
nothing is written: choosing the window is your decision.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
import pandas as pd

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_step import README, REPO_ROOT, is_synthetic, update_readme  # noqa: E402

IMG = REPO_ROOT / "docs" / "img" / "speed_estimators.png"
ROW_1MS = "Speed estimator: noise at low RPM, 1 ms window"
ROW_CHOSEN = "Speed estimator: noise at low RPM, chosen window"


def load(path: Path) -> tuple[np.ndarray, np.ndarray]:
    df = pd.read_csv(path, comment="#")
    if not {"time_us", "count"} <= set(df.columns):
        sys.exit(f"{path}: expected columns time_us,count")
    df = df.dropna().sort_values("time_us").reset_index(drop=True)
    if len(df) < 100:
        sys.exit(f"{path}: only {len(df)} rows; log a few seconds at 1 kHz")
    return df["time_us"].to_numpy(float) / 1e6, df["count"].to_numpy(float)


def estimate(t: np.ndarray, c: np.ndarray, window_s: float, cpr: float) -> np.ndarray:
    """Backward-window estimate at each sample: counts over the last window_s -> RPM."""
    rpm = np.full(t.size, np.nan)
    # Index of the last sample at or before (t - window). The small tolerance
    # absorbs timestamp rounding so a 1 ms window at 1 kHz uses the previous sample.
    j = np.searchsorted(t, t - window_s + 1e-6, side="right") - 1
    ok = (j >= 0) & (j < np.arange(t.size))
    dt = t[ok] - t[j[ok]]
    rpm[ok] = (c[ok] - c[j[ok]]) / cpr / dt * 60.0
    return rpm


def delay(t: np.ndarray, c: np.ndarray, rpm: np.ndarray, cpr: float, t0: float, t1: float) -> float:
    """How many seconds the estimate runs behind the real speed during a step.

    A late estimate draws the same curve further to the right, so the area between
    the two curves is (delay x step height). Random jumps go up and down equally
    and cancel out in an area, so one noisy 1 ms reading can't decide the answer.
    The real speed comes from counts taken equally before and after each moment,
    which makes it not late. t0..t1 must start and end at a steady speed.
    """
    half = 0.005
    real = (np.interp(t + half, t, c) - np.interp(t - half, t, c)) / cpr / (2 * half) * 60.0
    m = (t >= t0) & (t <= t1) & ~np.isnan(rpm)
    n = int(m.sum()) // 20
    if n < 5:
        return float("nan")
    height = np.mean(real[m][-n:]) - np.mean(real[m][:n])
    if abs(height) < 1.0:
        return float("nan")   # no speed change in this part of the recording
    return float(np.mean(real[m] - rpm[m]) * (t[m][-1] - t[m][0]) / height)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", type=Path)
    ap.add_argument("--cpr", type=float, required=True, help="measured encoder counts per output-shaft rev")
    ap.add_argument("--windows", default="1,2,5,10,20", help="windows in ms (default 1,2,5,10,20)")
    ap.add_argument("--steady", type=float, nargs=2, metavar=("T0", "T1"), required=True,
                    help="seconds where the speed is steady (for noise), ideally at low RPM")
    ap.add_argument("--step", type=float, nargs=2, metavar=("T0", "T1"),
                    help="seconds containing one duty step (for lag)")
    ap.add_argument("--chosen", type=float, help="your chosen window in ms: write the README rows")
    ap.add_argument("--out", type=Path, default=IMG)
    ap.add_argument("--readme", type=Path, default=README)
    ap.add_argument("--allow-synthetic", action="store_true", help="script testing only; run analyze_step.py --reset after")
    args = ap.parse_args()

    windows = sorted({float(w) for w in args.windows.split(",")} | ({args.chosen} if args.chosen else set()))
    if 1.0 not in windows:
        windows = [1.0] + windows
    t, c = load(args.csv)
    synthetic = is_synthetic(args.csv)
    est = {w: estimate(t, c, w / 1000.0, args.cpr) for w in windows}

    s0, s1 = args.steady
    steady = (t >= s0) & (t <= s1)
    ref = delay(t, c, est[1.0], args.cpr, *args.step) if args.step else float("nan")

    print(f"File: {args.csv}{'   [SYNTHETIC TEST DATA]' if synthetic else ''}")
    print(f"Steady window {s0}-{s1} s, mean speed {np.nanmean(est[max(windows)][steady]):.1f} RPM")
    print(f"{'window':>8} {'resolution':>12} {'noise (std)':>12} {'lag vs 1 ms':>12}")
    results = {}
    for w in windows:
        noise = float(np.nanstd(est[w][steady]))
        res = 60.0 / (args.cpr * w / 1000.0)
        lag = (delay(t, c, est[w], args.cpr, *args.step) - ref) * 1000.0 if args.step else float("nan")
        results[w] = (noise, lag)
        lag_s = f"{lag:+.1f} ms" if not np.isnan(lag) else "-"
        print(f"{w:>6.0f} ms {res:>8.1f} RPM {noise:>8.2f} RPM {lag_s:>12}")

    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    fig, ax = plt.subplots(figsize=(8, 4.5))
    for w in windows:
        ax.plot(t, est[w], label=f"{w:.0f} ms window", linewidth=0.8 if w == 1.0 else 1.4)
    ax.set_xlabel("time (s)")
    ax.set_ylabel("estimated speed (RPM)")
    ax.set_title("Speed estimate vs counting window (same encoder trace)")
    ax.grid(True, alpha=0.3)
    ax.legend()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    fig.tight_layout()
    fig.savefig(args.out, dpi=150)
    print(f"Saved plot to {args.out}")

    if args.chosen is None:
        return 0
    if synthetic and not args.allow_synthetic:
        print("\nNot writing the README: this file is marked SYNTHETIC. Stats must come from real data.")
        return 2
    try:
        cell = f"[{args.csv.name}]({args.csv.resolve().relative_to(args.readme.resolve().parent).as_posix()})"
    except ValueError:
        cell = args.csv.name
    n1, _ = results[1.0]
    nc, lagc = results[args.chosen]
    lag_txt = f", {lagc:+.1f} ms lag" if not np.isnan(lagc) else ""
    changed = update_readme(args.readme, {
        ROW_1MS: (f"±{n1:.1f} RPM", cell),
        ROW_CHOSEN: (f"±{nc:.1f} RPM ({args.chosen:.0f} ms window{lag_txt})", cell),
    })
    print(f"\nUpdated {len(changed)} rows in {args.readme}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
