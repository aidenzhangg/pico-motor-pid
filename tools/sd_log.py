#!/usr/bin/env python3
"""Prepare a microSD card for the firmware's log, and copy the log off it.

The firmware (built with -DENABLE_SD=ON) only overwrites a file that already
exists, so make that file once per card:

    python tools/sd_log.py prepare E:\\
    python tools/sd_log.py extract E:\\ --name speed_step

The card must be formatted as FAT32 (cards over 32 GB usually come as exFAT).
prepare never replaces an existing LOG.CSV unless you add --force.
"""

from __future__ import annotations

import argparse
import sys
from datetime import datetime
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
FILE_NAME = "LOG.CSV"
END_MARKER = "# end"
HEADERS = ("time_ms,setpoint,measured,output", "time_us,count")


def prepare(card: Path, megabytes: int, force: bool) -> int:
    path = card / FILE_NAME
    if path.exists() and not force:
        sys.exit(f"{path} already exists. Extract it first, then use --force to replace it.")
    with open(path, "wb") as f:
        for _ in range(megabytes):
            f.write(bytes(1024 * 1024))
    print(f"Made {path} ({megabytes} MB). Eject the card properly before removing it.")
    return 0


def clean_log(text: str) -> tuple[list[str], bool]:
    """Return the lines of the newest log, and whether it was closed properly.

    The file keeps old text after the newest log. If the power went off before
    the end marker was written, old lines follow directly, so also stop where
    the time jumps backwards or a line is damaged.
    """
    lines = text.split("\0", 1)[0].splitlines()
    if not lines or lines[0] not in HEADERS:
        return [], False
    columns = lines[0].count(",") + 1
    good, last_time = [lines[0]], float("-inf")
    for line in lines[1:]:
        if line == END_MARKER:
            return good, True
        if not line:
            continue
        try:
            values = [float(v) for v in line.split(",")]
        except ValueError:
            break
        if len(values) != columns or values[0] < last_time:
            break
        last_time = values[0]
        good.append(line)
    return good, False


def extract(card: Path, name: str) -> int:
    path = card / FILE_NAME
    if not path.exists():
        sys.exit(f"{path} not found")
    lines, complete = clean_log(path.read_bytes().decode("ascii", errors="replace"))
    if len(lines) < 2:
        sys.exit("No log on the card yet.")
    out = REPO_ROOT / "data" / f"{datetime.now():%Y%m%d_%H%M%S}_{name}.csv"
    out.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"Saved {len(lines) - 1} samples to {out}")
    if not complete:
        print("Warning: the log was cut off (no end marker), so its last moments may be missing.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("prepare", help="make an empty LOG.CSV on the card")
    p.add_argument("card", type=Path, help="the card's drive, e.g. E:\\")
    p.add_argument("--mb", type=int, default=64, help="size in MB (default 64)")
    p.add_argument("--force", action="store_true", help="replace an existing LOG.CSV")
    e = sub.add_parser("extract", help="copy the newest log into data/")
    e.add_argument("card", type=Path)
    e.add_argument("--name", default="sd_log")
    args = ap.parse_args()
    if args.cmd == "prepare":
        return prepare(args.card, args.mb, args.force)
    return extract(args.card, args.name)


if __name__ == "__main__":
    sys.exit(main())
