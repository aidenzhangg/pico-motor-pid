#!/usr/bin/env python3
"""Checks tools/run_hil_suite.py against the simulated board.

Usage: python tests/test_hil_suite.py <path to sim_board>
"""

import sqlite3
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
try:
    import run_hil_suite as hil
except ImportError as e:
    print(f"skipped: {e}. Run: pip install -r tools/requirements.txt")
    sys.exit(77)

SIM = Path(sys.argv[1])


class BreaksPart(hil.SimPort):
    """Raises an error partway through, and remembers what was sent."""

    def __init__(self, error, on):
        super().__init__(SIM)
        self.error, self.on, self.sent = error, on, []

    def send(self, command):
        self.sent.append(command)
        super().send(command)

    def run(self, seconds):
        if self.error and self.sent and self.sent[-1] == self.on:
            error, self.error = self.error, None
            raise error
        return super().run(seconds)


def test_full_run(tmp):
    readme = (ROOT / "README.md").read_bytes()
    done = subprocess.run([sys.executable, str(ROOT / "tools" / "run_hil_suite.py"),
                           "--sim", str(SIM), "--sim-out", str(tmp)], capture_output=True, text=True)
    assert done.returncode == 0, done.stdout + done.stderr
    assert "Motor stopped." in done.stdout
    assert len(list(tmp.glob("*.csv"))) == 6
    assert all("SYNTHETIC" in p.read_text() for p in tmp.glob("*.csv"))
    con = sqlite3.connect(tmp / "runs.db")
    assert con.execute("SELECT COUNT(*), MIN(synthetic) FROM runs").fetchone() == (6, 1)
    assert con.execute("SELECT COUNT(*) FROM runs WHERE kind != 'openloop' AND kp > 0").fetchone() == (5,)
    for setpoint, final in con.execute("SELECT setpoint, y_final FROM metrics"):
        assert abs(setpoint - final) < 3, (setpoint, final)
    con.close()
    assert (ROOT / "README.md").read_bytes() == readme, "a simulation changed the README"


def test_readme_rows(tmp):
    """The README update works, tried on a copy."""
    port = hil.SimPort(SIM)
    rows = hil.run_suite(hil.Suite(port, tmp, tmp / "runs.db", True, ""))
    port.close()
    copy = tmp / "README.md"
    copy.write_bytes((ROOT / "README.md").read_bytes())
    assert sorted(hil.update_readme(copy, rows)) == sorted(rows)
    # Settling time may stay TBD: with a 10 ms window the speed reading jumps by
    # more than the 2 % band, so the analysis rightly won't call it settled.
    missing = [label for label, (value, _) in rows.items() if value == hil.TBD]
    assert all("settling" in label for label in missing), rows


def test_always_stops(tmp):
    for error in (KeyboardInterrupt(), OSError("read failed"), hil.SuiteError("STALL")):
        for on in ("duty 1.0", "speed 120", "pos 90"):
            port = BreaksPart(error, on)
            out = tmp / f"{type(error).__name__}_{on.replace(' ', '_')}"   # a fresh folder each time
            try:
                hil.run_suite(hil.Suite(port, out, out / "runs.db", True, ""))
                raise AssertionError("the error was hidden")
            except type(error):
                pass
            assert port.sent[-3:] == ["speed 0", "stop", "log off"], port.sent[-3:]
            port.send("help")
            assert any("now: OFF" in line for line in port.run(0.1))
            port.close()


if __name__ == "__main__":
    for test in (test_full_run, test_readme_rows, test_always_stops):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            test(Path(d))
        print(f"{test.__name__} OK")
