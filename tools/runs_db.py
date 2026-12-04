#!/usr/bin/env python3
"""Store logged runs in a SQLite database and query them with SQL.

Every CSV from tools/log_serial.py can be added as a "run". The database keeps
the raw samples, the gains and notes for the run, and the step-response
metrics (computed with the same code as tools/analyze_step.py), so you can
compare runs with SQL instead of opening CSVs one by one.

Database: data/runs.db (SQLite, a single file; gitignored because it can be
rebuilt from the CSVs in data/).

Tables:
    runs     (id, csv_path, name, kind, added_at, kp, ki, kd, notes, synthetic, n_samples)
    samples  (run_id, time_ms, setpoint, measured, output)
    metrics  (run_id, setpoint, y0, y_final, rise_s, overshoot_pct, settling_s, sse, sse_pct)
    view run_summary = runs joined with metrics

Examples:
    python tools/runs_db.py add data/speed_p.csv --kind speed --kp 0.01 --notes "P only"
    python tools/runs_db.py list
    python tools/runs_db.py query "SELECT name, kp, ki, overshoot_pct FROM run_summary ORDER BY overshoot_pct"
    python tools/runs_db.py query "SELECT kind, COUNT(*), AVG(settling_s) FROM run_summary GROUP BY kind"
    python tools/runs_db.py export 3 --out data/run3.csv
    python tools/runs_db.py delete 3

Files marked SYNTHETIC are refused unless --allow-synthetic is given, and are
flagged synthetic=1 in the database so they can't be mistaken for real data.
"""

from __future__ import annotations

import argparse
import csv
import math
import sqlite3
import sys
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from analyze_step import COLUMNS, REPO_ROOT, analyze, is_synthetic, load_csv  # noqa: E402

DEFAULT_DB = REPO_ROOT / "data" / "runs.db"

SCHEMA = """
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS runs (
    id         INTEGER PRIMARY KEY,
    csv_path   TEXT NOT NULL UNIQUE,
    name       TEXT,
    kind       TEXT NOT NULL CHECK (kind IN ('speed', 'position', 'openloop')),
    added_at   TEXT NOT NULL,
    kp         REAL,
    ki         REAL,
    kd         REAL,
    notes      TEXT,
    synthetic  INTEGER NOT NULL DEFAULT 0,
    n_samples  INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS samples (
    run_id   INTEGER NOT NULL REFERENCES runs(id) ON DELETE CASCADE,
    time_ms  REAL NOT NULL,
    setpoint REAL NOT NULL,
    measured REAL NOT NULL,
    output   REAL NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_samples_run ON samples(run_id, time_ms);

CREATE TABLE IF NOT EXISTS metrics (
    run_id        INTEGER PRIMARY KEY REFERENCES runs(id) ON DELETE CASCADE,
    setpoint      REAL,
    y0            REAL,
    y_final       REAL,
    rise_s        REAL,
    overshoot_pct REAL,
    settling_s    REAL,
    sse           REAL,
    sse_pct       REAL
);

CREATE VIEW IF NOT EXISTS run_summary AS
SELECT r.id, r.name, r.kind, r.kp, r.ki, r.kd, r.synthetic, r.n_samples, r.added_at,
       m.setpoint, m.rise_s, m.overshoot_pct, m.settling_s, m.sse, m.sse_pct,
       r.notes, r.csv_path
FROM runs r LEFT JOIN metrics m ON m.run_id = r.id;
"""


def connect(db: Path) -> sqlite3.Connection:
    db.parent.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(db)
    con.executescript(SCHEMA)
    return con


def none_if_nan(x: float | None) -> float | None:
    return None if x is None or (isinstance(x, float) and math.isnan(x)) else float(x)


def rel_path(p: Path) -> str:
    p = p.resolve()
    try:
        return p.relative_to(REPO_ROOT).as_posix()
    except ValueError:
        return p.as_posix()


def cmd_add(con: sqlite3.Connection, args: argparse.Namespace) -> int:
    path: Path = args.csv
    if not path.exists():
        sys.exit(f"{path}: file not found")
    synthetic = is_synthetic(path)
    if synthetic and not args.allow_synthetic:
        sys.exit(f"{path} is marked SYNTHETIC. Only real data goes in the database "
                 "(use --allow-synthetic to test the script).")

    key = rel_path(path)
    old = con.execute("SELECT id FROM runs WHERE csv_path = ?", (key,)).fetchone()
    if old and not args.replace:
        sys.exit(f"{key} is already run {old[0]}. Use --replace to re-import it.")

    df = load_csv(path)
    stats = analyze(df) if args.kind != "openloop" else None

    with con:  # one transaction: all or nothing
        if old:
            con.execute("DELETE FROM runs WHERE id = ?", (old[0],))
        cur = con.execute(
            "INSERT INTO runs (csv_path, name, kind, added_at, kp, ki, kd, notes, synthetic, n_samples) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
            (key, args.name or path.stem, args.kind, datetime.now().isoformat(timespec="seconds"),
             args.kp, args.ki, args.kd, args.notes, int(synthetic), len(df)),
        )
        run_id = cur.lastrowid
        con.executemany(
            "INSERT INTO samples (run_id, time_ms, setpoint, measured, output) VALUES (?, ?, ?, ?, ?)",
            ((run_id, *map(float, row)) for row in df[COLUMNS].itertuples(index=False)),
        )
        if stats is not None:
            con.execute(
                "INSERT INTO metrics (run_id, setpoint, y0, y_final, rise_s, overshoot_pct, "
                "settling_s, sse, sse_pct) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                (run_id, *(none_if_nan(v) for v in (stats.setpoint, stats.y0, stats.y_final, stats.rise_s,
                                                    stats.overshoot_pct, stats.settling_s, stats.sse,
                                                    stats.sse_pct))),
            )

    tag = "  [SYNTHETIC]" if synthetic else ""
    print(f"Added run {run_id}: {key} ({len(df)} samples, kind={args.kind}){tag}")
    if args.kind != "openloop" and stats is None:
        print("  no setpoint step found, so no metrics were stored")
    return 0


def print_rows(cur: sqlite3.Cursor) -> None:
    cols = [d[0] for d in cur.description] if cur.description else []
    rows = cur.fetchall()
    if not cols:
        return

    def cell(v: object) -> str:
        if v is None:
            return "-"
        if isinstance(v, float):
            return f"{v:.4g}"
        return str(v)

    table = [cols] + [[cell(v) for v in r] for r in rows]
    widths = [max(len(r[i]) for r in table) for i in range(len(cols))]
    for n, r in enumerate(table):
        print("  ".join(c.ljust(w) for c, w in zip(r, widths)).rstrip())
        if n == 0:
            print("  ".join("-" * w for w in widths))
    print(f"({len(rows)} row{'s' if len(rows) != 1 else ''})")


def cmd_list(con: sqlite3.Connection, args: argparse.Namespace) -> int:
    print_rows(con.execute(
        "SELECT id, name, kind, kp, ki, kd, setpoint, rise_s, overshoot_pct, settling_s, sse, "
        "CASE synthetic WHEN 1 THEN 'yes' ELSE '' END AS synthetic, notes "
        "FROM run_summary ORDER BY id"))
    return 0


def cmd_query(db: Path, args: argparse.Namespace) -> int:
    if not db.exists():
        sys.exit(f"{db} doesn't exist yet. Add a run first.")
    # Read-only connection: a query can never change or delete data.
    con = sqlite3.connect(f"file:{db.as_posix()}?mode=ro", uri=True)
    try:
        print_rows(con.execute(args.sql))
    except sqlite3.Error as e:
        sys.exit(f"SQL error: {e}")
    finally:
        con.close()
    return 0


def cmd_export(con: sqlite3.Connection, args: argparse.Namespace) -> int:
    rows = con.execute("SELECT time_ms, setpoint, measured, output FROM samples "
                       "WHERE run_id = ? ORDER BY time_ms", (args.id,)).fetchall()
    if not rows:
        sys.exit(f"run {args.id} not found")
    out = args.out or Path(f"run_{args.id}.csv")
    with open(out, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(COLUMNS)
        w.writerows(rows)
    print(f"Wrote {len(rows)} samples to {out}")
    return 0


def cmd_delete(con: sqlite3.Connection, args: argparse.Namespace) -> int:
    with con:
        n = con.execute("DELETE FROM runs WHERE id = ?", (args.id,)).rowcount
    print(f"Deleted run {args.id}" if n else f"run {args.id} not found")
    return 0 if n else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--db", type=Path, default=DEFAULT_DB, help="database file (default: data/runs.db)")
    sub = ap.add_subparsers(dest="cmd", required=True)

    a = sub.add_parser("add", help="import a logged CSV as a run")
    a.add_argument("csv", type=Path)
    a.add_argument("--kind", choices=["speed", "position", "openloop"], required=True)
    a.add_argument("--name", help="short label (default: the file name)")
    a.add_argument("--kp", type=float)
    a.add_argument("--ki", type=float)
    a.add_argument("--kd", type=float)
    a.add_argument("--notes", help="free text: battery voltage, load, what you changed")
    a.add_argument("--replace", action="store_true", help="re-import a CSV that's already in the database")
    a.add_argument("--allow-synthetic", action="store_true", help="allow SYNTHETIC test files (script testing only)")

    sub.add_parser("list", help="show every run with its gains and metrics")

    q = sub.add_parser("query", help="run a read-only SQL query")
    q.add_argument("sql")

    e = sub.add_parser("export", help="write a run's samples back out as CSV")
    e.add_argument("id", type=int)
    e.add_argument("--out", type=Path)

    d = sub.add_parser("delete", help="remove a run and its samples")
    d.add_argument("id", type=int)

    args = ap.parse_args()
    if args.cmd == "query":
        return cmd_query(args.db, args)
    con = connect(args.db)
    try:
        return {"add": cmd_add, "list": cmd_list, "export": cmd_export, "delete": cmd_delete}[args.cmd](con, args)
    finally:
        con.close()


if __name__ == "__main__":
    sys.exit(main())
