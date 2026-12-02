#!/usr/bin/env python3
"""Plot a step response CSV (time_ms, setpoint, measured, output) to a PNG.

Top panel: setpoint and measured value. Bottom panel: controller output (duty).
Saves to docs/img/<csv name>.png unless --out is given.

Examples:
    python tools/plot_step.py data/20261215_143000_speed_step_pi.csv
    python tools/plot_step.py data/run.csv --title "Speed step, PI" --units RPM --show
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import matplotlib

import pandas as pd

REPO_ROOT = Path(__file__).resolve().parent.parent
IMG_DIR = REPO_ROOT / "docs" / "img"
COLUMNS = ["time_ms", "setpoint", "measured", "output"]


def load_csv(path: Path) -> pd.DataFrame:
    df = pd.read_csv(path, comment="#")
    missing = [c for c in COLUMNS if c not in df.columns]
    if missing:
        sys.exit(f"{path}: missing columns {missing}; expected {COLUMNS}")
    return df.dropna(subset=COLUMNS).reset_index(drop=True)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", type=Path, help="step response CSV")
    ap.add_argument("--out", type=Path, help="output PNG (default: docs/img/<csv stem>.png)")
    ap.add_argument("--title", help="plot title (default: CSV file name)")
    ap.add_argument("--units", default="", help="units of setpoint/measured, e.g. RPM or deg")
    ap.add_argument("--show", action="store_true", help="also open an interactive window")
    args = ap.parse_args()

    if not args.show:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    df = load_csv(args.csv)
    t = (df["time_ms"] - df["time_ms"].iloc[0]) / 1000.0
    unit_label = f" ({args.units})" if args.units else ""

    fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(9, 6),
                                   gridspec_kw={"height_ratios": [3, 1]})
    ax1.plot(t, df["setpoint"], "--", color="black", linewidth=1.2, label="setpoint")
    ax1.plot(t, df["measured"], color="tab:blue", linewidth=1.5, label="measured")
    ax1.set_ylabel(f"value{unit_label}")
    ax1.grid(True, alpha=0.3)
    ax1.legend(loc="best")
    ax1.set_title(args.title or args.csv.name)

    ax2.plot(t, df["output"], color="tab:orange", linewidth=1.2)
    ax2.set_ylabel("output (duty)")
    ax2.set_xlabel("time (s)")
    ax2.grid(True, alpha=0.3)

    fig.tight_layout()
    out = args.out or IMG_DIR / f"{args.csv.stem}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out, dpi=150)
    print(f"Saved {out}")
    if args.show:
        plt.show()
    return 0


if __name__ == "__main__":
    sys.exit(main())
