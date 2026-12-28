#!/usr/bin/env python3
"""Compute step-response stats from a CSV and write them into README.md.

Stats (all relative to the step start, i.e. the first sample with the new setpoint):
  - rise time      : 10% -> 90% of the actual change (y0 -> y_final)
  - overshoot      : (peak - y_final) / (y_final - y0) * 100, floored at 0
  - settling time  : time until |y - y_final| stays within 2% of |y_final - y0|
  - steady-state error : setpoint - y_final, where y_final is the mean of the
                         last 10% of the step segment

The README results table lives between <!-- STATS:START --> and <!-- STATS:END -->.
Only the rows for the chosen --kind are changed. A stat that can't be computed
(no step found, never reaches 90%, never settles) is written as "TBD".

Examples:
    python tools/analyze_step.py data/run.csv --kind speed
    python tools/analyze_step.py data/pos90.csv --kind position
    python tools/analyze_step.py data/run.csv --kind speed --no-readme   (print only)
    python tools/analyze_step.py --reset                                  (all values back to TBD)
"""

from __future__ import annotations

import argparse
import math
import sys
from dataclasses import dataclass
from pathlib import Path

import numpy as np
import pandas as pd

REPO_ROOT = Path(__file__).resolve().parent.parent
README = REPO_ROOT / "README.md"
START = "<!-- STATS:START -->"
END = "<!-- STATS:END -->"
COLUMNS = ["time_ms", "setpoint", "measured", "output"]
TBD = "TBD"
NO_DATA = "-"

# Exact metric labels used in the README table (first column).
ROWS = {
    "speed": {
        "rise": "Speed step: rise time (10-90%)",
        "overshoot": "Speed step: overshoot",
        "settling": "Speed step: settling time (2%)",
        "sse": "Speed step: steady-state error",
    },
    "position": {
        "overshoot": "Position step (90 deg): overshoot",
        "settling": "Position step (90 deg): settling time (2%)",
        "sse": "Position step (90 deg): steady-state error",
    },
}
DEFAULT_UNITS = {"speed": "RPM", "position": "deg"}


@dataclass
class StepStats:
    t_step_s: float
    y0: float
    y_final: float
    setpoint: float
    rise_s: float
    overshoot_pct: float
    settling_s: float
    sse: float
    sse_pct: float


def is_synthetic(path: Path) -> bool:
    with open(path, encoding="utf-8", errors="replace") as f:
        head = "".join(f.readline() for _ in range(5))
    return "SYNTHETIC" in head.upper()


def load_csv(path: Path) -> pd.DataFrame:
    df = pd.read_csv(path, comment="#")
    missing = [c for c in COLUMNS if c not in df.columns]
    if missing:
        sys.exit(f"{path}: missing columns {missing}; expected {COLUMNS}")
    df = df.dropna(subset=COLUMNS).sort_values("time_ms").reset_index(drop=True)
    if len(df) < 10:
        sys.exit(f"{path}: only {len(df)} rows, need a real step response")
    return df


def analyze(df: pd.DataFrame) -> StepStats | None:
    """Analyze the largest setpoint step in the file. Returns None if there is no step."""
    t = (df["time_ms"].to_numpy(dtype=float)) / 1000.0
    sp = df["setpoint"].to_numpy(dtype=float)
    y = df["measured"].to_numpy(dtype=float)

    d_sp = np.diff(sp)
    if not np.any(np.abs(d_sp) > 0):
        return None
    k = int(np.argmax(np.abs(d_sp))) + 1  # first sample with the new setpoint

    # Segment = from the step until the setpoint changes again (or end of file).
    later = np.nonzero(np.abs(d_sp[k:]) > 0)[0]
    end = k + int(later[0]) + 1 if later.size else len(df)
    ts, ys = t[k:end] - t[k], y[k:end]
    r = sp[k]
    if len(ys) < 10:
        return None

    pre = y[max(0, k - 10):k]
    y0 = float(np.mean(pre))
    n_tail = max(5, len(ys) // 10)
    y_final = float(np.mean(ys[-n_tail:]))
    delta = y_final - y0

    nan = float("nan")
    if abs(delta) < 1e-9:
        return StepStats(t[k], y0, y_final, r, nan, nan, nan, r - y_final, nan)

    norm = (ys - y0) / delta

    # Rise time 10-90 %
    rise = nan
    i10 = np.nonzero(norm >= 0.1)[0]
    if i10.size:
        i90 = np.nonzero(norm[i10[0]:] >= 0.9)[0]
        if i90.size:
            rise = float(ts[i10[0] + i90[0]] - ts[i10[0]])

    overshoot = max(0.0, (float(np.max(norm)) - 1.0) * 100.0)

    # 2 % settling time: the first sample after the last excursion outside the band.
    band = 0.02 * abs(delta)
    outside = np.nonzero(np.abs(ys - y_final) > band)[0]
    if outside.size == 0:
        settling = 0.0
    elif outside[-1] >= len(ys) - n_tail:
        settling = nan  # still leaving the band inside the final window: not settled
    else:
        settling = float(ts[outside[-1] + 1])

    sse = r - y_final
    step_size = abs(r - y0)
    sse_pct = abs(sse) / step_size * 100.0 if step_size > 0 else nan
    return StepStats(float(t[k]), y0, y_final, r, rise, overshoot, settling, sse, sse_pct)


def fmt(stats: StepStats, kind: str, units: str) -> dict[str, str]:
    def ok(x: float) -> bool:
        return x is not None and not math.isnan(x)

    out: dict[str, str] = {}
    out["rise"] = f"{stats.rise_s * 1000:.0f} ms" if ok(stats.rise_s) else TBD
    out["overshoot"] = f"{stats.overshoot_pct:.1f} %" if ok(stats.overshoot_pct) else TBD
    out["settling"] = f"{stats.settling_s * 1000:.0f} ms" if ok(stats.settling_s) else TBD
    if not ok(stats.sse):
        out["sse"] = TBD
    elif kind == "position":
        out["sse"] = f"{stats.sse:.2f} {units}"
    else:
        pct = f" ({stats.sse_pct:.1f} % of step)" if ok(stats.sse_pct) else ""
        out["sse"] = f"{stats.sse:.1f} {units}{pct}"
    return out


def split_row(line: str) -> list[str] | None:
    s = line.strip()
    if not (s.startswith("|") and s.endswith("|")):
        return None
    return [c.strip() for c in s[1:-1].split("|")]


def join_row(cells: list[str]) -> str:
    return "| " + " | ".join(cells) + " |"


def update_readme(readme: Path, updates: dict[str, tuple[str, str]] | None) -> list[str]:
    """updates: {metric label: (value, data cell)}. None = reset every row to TBD.

    Returns the labels that were changed. Columns: Metric | Value | Data | How it's measured.
    """
    # newline="" keeps the file's existing line endings untouched on Windows.
    with open(readme, encoding="utf-8", newline="") as f:
        text = f.read()
    eol = "\r\n" if "\r\n" in text else "\n"
    if START not in text or END not in text:
        sys.exit(f"{readme}: STATS markers not found")
    before, rest = text.split(START, 1)
    block, after = rest.split(END, 1)

    changed: list[str] = []
    seen: set[str] = set()
    new_lines = []
    for line in block.split(eol):
        cells = split_row(line)
        if cells is None or len(cells) < 3 or cells[0] in ("Metric",) or set(cells[0]) <= set("-: "):
            new_lines.append(line)
            continue
        label = cells[0]
        if updates is None:
            cells[1], cells[2] = TBD, NO_DATA
            changed.append(label)
        elif label in updates:
            cells[1], cells[2] = updates[label]
            seen.add(label)
            changed.append(label)
        new_lines.append(join_row(cells))

    if updates is not None:
        # A result with no row yet (position control, for example) gets a new row
        # at the end of the table.
        last = max((i for i, line in enumerate(new_lines) if split_row(line)), default=None)
        if last is None:
            sys.exit(f"{readme}: no table between the STATS markers")
        for label, (value, data) in updates.items():
            if label not in seen:
                last += 1
                new_lines.insert(last, join_row([label, value, data, "Script in `tools/`"]))
                changed.append(label)

    with open(readme, "w", encoding="utf-8", newline="") as f:
        f.write(before + START + eol.join(new_lines) + END + after)
    return changed


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", type=Path, nargs="?", help="step response CSV (time_ms,setpoint,measured,output)")
    ap.add_argument("--kind", choices=["speed", "position"], help="which README rows to fill")
    ap.add_argument("--units", help="units of measured/setpoint (default: RPM for speed, deg for position)")
    ap.add_argument("--readme", type=Path, default=README, help="README to update (default: repo README.md)")
    ap.add_argument("--no-readme", action="store_true", help="print the stats only, don't touch the README")
    ap.add_argument("--reset", action="store_true", help="set every stat in the README table back to TBD")
    ap.add_argument("--allow-synthetic", action="store_true",
                    help="allow writing stats from a file marked SYNTHETIC (script testing only; "
                         "run --reset afterwards)")
    args = ap.parse_args()

    if args.reset:
        changed = update_readme(args.readme, None)
        print(f"Reset {len(changed)} stats to {TBD} in {args.readme}")
        return 0

    if args.csv is None or args.kind is None:
        ap.error("csv and --kind are required (or use --reset)")

    units = args.units or DEFAULT_UNITS[args.kind]
    synthetic = is_synthetic(args.csv)
    df = load_csv(args.csv)
    stats = analyze(df)
    if stats is None:
        print("No setpoint step found in the file; nothing to analyze.")
        return 1

    values = fmt(stats, args.kind, units)
    print(f"File:            {args.csv}{'   [SYNTHETIC TEST DATA]' if synthetic else ''}")
    print(f"Step at t =      {stats.t_step_s:.3f} s, {stats.y0:.3f} -> setpoint {stats.setpoint:.3f} {units}")
    print(f"Final value:     {stats.y_final:.3f} {units}")
    print(f"Rise (10-90%):   {values['rise']}")
    print(f"Overshoot:       {values['overshoot']}")
    print(f"Settling (2%):   {values['settling']}")
    print(f"Steady-state err: {values['sse']}")

    if args.no_readme:
        return 0
    if synthetic and not args.allow_synthetic:
        print("\nNot writing the README: this file is marked SYNTHETIC. Stats must come from real data.")
        return 2

    try:
        data_ref = args.csv.resolve().relative_to(args.readme.resolve().parent).as_posix()
        data_cell = f"[{args.csv.name}]({data_ref})"
    except ValueError:
        data_cell = args.csv.name

    updates = {}
    for key, label in ROWS[args.kind].items():
        v = values[key]
        updates[label] = (v, NO_DATA if v == TBD else data_cell)
    changed = update_readme(args.readme, updates)
    print(f"\nUpdated {len(changed)} rows in {args.readme}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
