#!/usr/bin/env python3
"""Run the full bench test on the Pico 2 over USB serial (hardware in the loop).

Sequence (about 1 minute):
  1. open-loop duty sweep, 10 % to 100 %
  2. speed steps to 60, 120 and 180 RPM
  3. position steps 0 -> 90 and 90 -> 0 degrees

Every run is saved to data/ as a CSV and added to data/runs.db. If the whole
sequence succeeds, the README stats are filled in: max no-load speed from the
sweep, the speed rows from the 120 RPM step, the position rows from 0 -> 90.

The motor is always told to stop ("speed 0", "stop") on exit, including on an
error or Ctrl+C. If the USB cable comes out, that message can't arrive: switch
off the battery pack.

Examples:
    python tools/run_hil_suite.py --port COM3 --notes "4xAA at 6.1 V, no load"
    python tools/run_hil_suite.py --port COM3 --no-readme
    python tools/run_hil_suite.py --sim tests/build/sim_board.exe

--sim runs the same firmware on a simulated motor. Its files are marked
SYNTHETIC, go in a separate folder, and never reach data/ or the README.
"""

from __future__ import annotations

import argparse
import re
import signal
import subprocess
import sys
import time
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import runs_db  # noqa: E402
from analyze_step import COLUMNS, NO_DATA, README, REPO_ROOT, ROWS, TBD, analyze, fmt, load_csv, update_readme  # noqa: E402
from log_serial import parse_row  # noqa: E402

SPEEDS_RPM = (60, 120, 180)
README_SPEED_RPM = 120
SWEEP_DUTIES = [i / 10 for i in range(1, 11)]
ROW_MAX_SPEED = "Max no-load speed (RPM)"


class SuiteError(RuntimeError):
    """The sequence can't go on. The motor is stopped before this is reported."""


class SerialPort:
    """The real board."""

    def __init__(self, port: str):
        import serial
        self.ser = serial.Serial(port, 115200, timeout=0.05, write_timeout=2)
        self.ser.reset_input_buffer()
        self.partial = b""

    def send(self, command: str) -> None:
        self.ser.write((command + "\n").encode("ascii"))

    def run(self, seconds: float) -> list[str]:
        """Wait this long and return the lines that arrived."""
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.partial += self.ser.read(self.ser.in_waiting or 1)
        *lines, self.partial = self.partial.split(b"\n")
        return [line.decode("utf-8", errors="replace").strip() for line in lines]

    def close(self) -> None:
        self.ser.close()


class SimPort:
    """The firmware on a simulated motor (tests/sim_board.c). Runs faster than real time."""

    def __init__(self, program: Path):
        self.proc = subprocess.Popen([str(program)], stdin=subprocess.PIPE,
                                     stdout=subprocess.PIPE, text=True)

    def send(self, command: str) -> None:
        self.proc.stdin.write(command + "\n")

    def run(self, seconds: float) -> list[str]:
        self.proc.stdin.write(f"@run {round(seconds * 1000)}\n")
        self.proc.stdin.flush()
        lines = []
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise SuiteError("the simulated board stopped")
            if line.strip() == "@done":
                return lines
            lines.append(line.strip())

    def close(self) -> None:
        self.proc.stdin.close()
        self.proc.wait(timeout=5)


class Suite:
    def __init__(self, port, out_dir: Path, db: Path, synthetic: bool, notes: str):
        self.port, self.out_dir, self.db = port, out_dir, db
        self.synthetic, self.notes = synthetic, notes
        self.stamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        self.gains: dict[str, float] = {}

    # ---- talking to the board ----

    def run(self, seconds: float) -> list[str]:
        """Let time pass. Stops the whole suite if the firmware reports a problem."""
        lines = self.port.run(seconds)
        for line in lines:
            if line.startswith("#"):
                print(f"  {line}")
            if re.match(r"# (STALL|WRONG WAY|unknown command)", line) or \
               re.search(r": (send stop first|value out of range|measure ENCODER)", line):
                raise SuiteError(line.lstrip("# "))
        return lines

    def command(self, text: str, seconds: float = 0.0) -> list[str]:
        self.port.send(text)
        return self.run(seconds) if seconds else []

    def stop_motor(self) -> None:
        self.port.send("speed 0")
        self.port.send("stop")
        self.port.send("log off")

    def read_config(self) -> dict[str, float]:
        text = "\n".join(self.port_help())
        found = re.search(r"# config (.*)", text)
        if not found:
            raise SuiteError("no reply to 'help'. Is the latest firmware on the board?")
        return {k: float(v) for k, v in (item.split("=") for item in found[1].split())}

    def port_help(self) -> list[str]:
        self.port.send("help")
        return self.port.run(0.5)

    # ---- saving ----

    def save(self, name: str, kind: str, lines: list[str]) -> Path:
        """Write one run to CSV and add it to the database."""
        rows = [line for line in lines if parse_row(line)]
        dropped = re.search(r"(\d+) samples dropped", "\n".join(lines))
        if not dropped:
            raise SuiteError(f"{name}: the log didn't finish cleanly")
        if int(dropped[1]) or len(rows) < 100:
            raise SuiteError(f"{name}: incomplete log ({len(rows)} samples, {dropped[1]} dropped)")

        path = self.out_dir / f"{self.stamp}_hil_{name}.csv"
        self.out_dir.mkdir(parents=True, exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            if self.synthetic:
                f.write("# SYNTHETIC: simulated motor, not real data\n")
            f.write("\n".join([",".join(COLUMNS), *rows]) + "\n")

        con = runs_db.connect(self.db)
        try:
            runs_db.cmd_add(con, argparse.Namespace(
                csv=path, kind=kind, name=f"hil_{name}", notes=self.notes, replace=False,
                allow_synthetic=self.synthetic, **self.gains))
        finally:
            con.close()
        return path

    # ---- the tests ----

    def duty_sweep(self) -> tuple[Path, float]:
        print("Open-loop duty sweep")
        self.gains = {"kp": None, "ki": None, "kd": None}
        lines = self.command("log on", 0.2)
        for duty in SWEEP_DUTIES:
            lines += self.command(f"duty {duty:.1f}", 1.5)
        lines += self.command("log off", 0.5)
        self.command("stop", 1.5)
        path = self.save("duty_sweep", "openloop", lines)

        df = load_csv(path)
        top = 0.0
        print("  duty   RPM")
        for duty in SWEEP_DUTIES:
            part = df[(df["output"] - duty).abs() < 0.001]
            top = float(part["measured"].tail(len(part) // 3).mean())   # after it settles
            print(f"  {duty:.1f}  {top:6.1f}")
        return path, top

    def speed_step(self, rpm: int) -> Path:
        print(f"Speed step to {rpm} RPM")
        lines = self.command("log on", 0.5)
        lines += self.command(f"speed {rpm}", 0.1)
        config = self.read_config_from(lines)
        lines += self.run(4.0)
        lines += self.command("log off", 0.5)
        self.command("speed 0", 1.0)
        self.gains = config
        return self.save(f"speed_{rpm}", "speed", lines)

    def read_config_from(self, lines: list[str]) -> dict[str, float]:
        """Ask for the gains in use without losing log lines."""
        reply = self.command("help", 0.3)
        lines += reply
        found = re.search(r"# config (.*)", "\n".join(reply))
        if not found:
            raise SuiteError("couldn't read the gains")
        values = dict(item.split("=") for item in found[1].split())
        return {k: float(values[k]) for k in ("kp", "ki", "kd")}

    def position_step(self, start: int, target: int) -> Path:
        print(f"Position step {start} -> {target} degrees")
        self.command(f"pos {start}", 1.0)
        lines = self.command("log on", 0.5)
        lines += self.command(f"pos {target}", 0.1)
        config = self.read_config_from(lines)
        lines += self.run(3.0)
        lines += self.command("log off", 0.5)
        self.gains = config
        return self.save(f"pos_{start}_to_{target}", "position", lines)

    def run_all(self) -> dict[str, tuple[str, str]]:
        """Run everything. Returns the README rows."""
        self.command("log off")
        self.command("stop", 0.5)
        config = self.read_config()
        if config["counts_per_rev"] == 0:
            raise SuiteError("ENCODER_COUNTS_PER_REV is 0. Measure it, set it in "
                             "firmware/encoder.h, then build and flash")

        sweep, top_speed = self.duty_sweep()
        speed = {rpm: self.speed_step(rpm) for rpm in SPEEDS_RPM}
        self.command("zero", 0.2)
        there = self.position_step(0, 90)
        self.position_step(90, 0)
        self.command("stop", 0.5)

        rows = {ROW_MAX_SPEED: (f"{top_speed:.0f}", self.link(sweep))}
        for kind, path, units in (("speed", speed[README_SPEED_RPM], "RPM"), ("position", there, "deg")):
            stats = analyze(load_csv(path))
            if stats is None:
                raise SuiteError(f"{path.name}: no step found")
            values = fmt(stats, kind, units)
            for key, label in ROWS[kind].items():
                rows[label] = (values[key], NO_DATA if values[key] == TBD else self.link(path))
        return rows

    @staticmethod
    def link(path: Path) -> str:
        return f"[{path.name}](data/{path.name})"


def run_suite(suite: Suite) -> dict[str, tuple[str, str]]:
    """Run everything and always stop the motor, whatever happens."""
    try:
        return suite.run_all()
    finally:
        try:
            suite.stop_motor()
            suite.port.run(0.3)
            print("Motor stopped.")
        except Exception as error:   # e.g. the cable came out
            print(f"COULD NOT STOP THE MOTOR ({error}). Switch off the battery pack now.", file=sys.stderr)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    where = ap.add_mutually_exclusive_group(required=True)
    where.add_argument("--port", help="serial port of the Pico, e.g. COM3")
    where.add_argument("--sim", type=Path, help="path to the sim_board program (built by tests/)")
    ap.add_argument("--notes", default="", help="battery voltage, load, what changed")
    ap.add_argument("--no-readme", action="store_true", help="don't update the README stats")
    ap.add_argument("--yes", action="store_true", help="skip the safety question")
    ap.add_argument("--sim-out", type=Path, default=REPO_ROOT / "tests" / "build" / "sim_results",
                    help="where --sim saves its files")
    args = ap.parse_args()

    if args.port and not args.yes:
        print("The motor will run at up to full speed for about a minute, with NO load attached.")
        if input("Wiring checked, spool empty, someone watching? [y/N] ").strip().lower() != "y":
            return 1

    # Treat being closed or killed like Ctrl+C, so the motor still gets stopped.
    def interrupt(*_):
        raise KeyboardInterrupt
    for name in ("SIGTERM", "SIGBREAK"):
        if hasattr(signal, name):
            signal.signal(getattr(signal, name), interrupt)

    if args.sim:
        port, out_dir = SimPort(args.sim), args.sim_out
    else:
        port, out_dir = SerialPort(args.port), REPO_ROOT / "data"

    try:
        rows = run_suite(Suite(port, out_dir, out_dir / "runs.db", bool(args.sim), args.notes))
    except SuiteError as error:
        print(f"Stopped: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Interrupted.", file=sys.stderr)
        return 130
    finally:
        port.close()

    print("\nResults" + ("  [SIMULATED, not real data]" if args.sim else ""))
    for label, (value, _) in rows.items():
        print(f"  {label:45s} {value}")
    if args.sim or args.no_readme:
        print("README not changed.")
    else:
        update_readme(README, rows)
        print(f"Updated {len(rows)} rows in README.md")
    return 0


if __name__ == "__main__":
    sys.exit(main())
