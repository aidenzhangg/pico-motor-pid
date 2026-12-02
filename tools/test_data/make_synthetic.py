#!/usr/bin/env python3
"""Generate SYNTHETIC_speed_step.csv - FAKE data for testing the tools only.

An ideal second-order step (zeta = 0.5, wn = 25 rad/s) from 0 to 120 RPM with a
small fixed steady-state offset and seeded noise. It is NOT a measurement of
any motor and must never be used for README stats.
"""

from pathlib import Path

import numpy as np

OUT = Path(__file__).with_name("SYNTHETIC_speed_step.csv")

rng = np.random.default_rng(0)
dt = 0.01
t = np.arange(0.0, 1.5, dt)
t_step = 0.1
r = np.where(t >= t_step - 1e-9, 120.0, 0.0)

zeta, wn, gain = 0.5, 25.0, 0.98
wd = wn * np.sqrt(1 - zeta**2)
tau = np.clip(t - t_step, 0, None)
resp = 1 - np.exp(-zeta * wn * tau) * (np.cos(wd * tau) + zeta / np.sqrt(1 - zeta**2) * np.sin(wd * tau))
y = np.where(t >= t_step, 120.0 * gain * resp, 0.0) + rng.normal(0, 0.3, t.size)
u = np.clip(0.004 * (r - y) + 0.0075 * y, -1, 1)

with open(OUT, "w", newline="", encoding="utf-8") as f:
    f.write("# SYNTHETIC TEST DATA - NOT A REAL MEASUREMENT. For testing tools/ only. Never use for README stats.\n")
    f.write("time_ms,setpoint,measured,output\n")
    for ti, ri, yi, ui in zip(t, r, y, u):
        f.write(f"{ti * 1000:.0f},{ri:.1f},{yi:.2f},{ui:.3f}\n")
print(f"Wrote {OUT}")
