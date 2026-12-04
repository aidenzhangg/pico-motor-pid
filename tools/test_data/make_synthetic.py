#!/usr/bin/env python3
"""Generate the SYNTHETIC_*.csv files - FAKE data for testing the tools only.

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

# --- Load test pair (open loop vs PI) and a raw encoder trace -----------------
# Also FAKE. A separate RNG keeps SYNTHETIC_speed_step.csv byte-identical.
HEADER = "# SYNTHETIC TEST DATA - NOT A REAL MEASUREMENT. For testing tools/ only. Never use for README stats.\n"
rng2 = np.random.default_rng(1)
dt2 = 0.001
t2 = np.arange(0.0, 3.0, dt2)
t_load = 1.0
target = 120.0
loaded = t2 >= t_load

# Open loop: speed sags to a lower level with a first-order lag and stays there.
y_open = target - 25.0 * loaded * (1 - np.exp(-np.clip(t2 - t_load, 0, None) / 0.08))
y_open += rng2.normal(0, 0.8, t2.size)
# PI: dips, then a damped recovery back to the target.
tau2 = np.clip(t2 - t_load, 0, None)
y_pi = target - loaded * 18.0 * (tau2 / 0.03) * np.exp(1 - tau2 / 0.03)  # dip peaks 30 ms after the load
y_pi += rng2.normal(0, 0.8, t2.size)

for name, y_run, duty in (("SYNTHETIC_load_open.csv", y_open, 0.62), ("SYNTHETIC_load_pi.csv", y_pi, None)):
    with open(Path(__file__).with_name(name), "w", newline="", encoding="utf-8") as f:
        f.write(HEADER)
        f.write("time_ms,setpoint,measured,output\n")
        for ti, yi in zip(t2, y_run):
            u = duty if duty is not None else min(1.0, 0.62 + 0.01 * (target - yi))
            f.write(f"{ti * 1000:.0f},{target:.1f},{yi:.2f},{u:.3f}\n")
    print(f"Wrote {name}")

# Raw encoder trace: 30 RPM, then a step to 90 RPM at 2.5 s; 1400 counts/rev.
cpr = 1400.0
t3 = np.arange(0.0, 4.0, 0.001)
rpm3 = np.where(t3 < 2.5, 30.0, 30.0 + 60.0 * (1 - np.exp(-(t3 - 2.5) / 0.05)))
pos = np.cumsum(rpm3 / 60.0 * cpr * 0.001)
count = np.floor(pos + rng2.uniform(0, 1, t3.size) * 0.3).astype(int)
with open(Path(__file__).with_name("SYNTHETIC_encoder_raw.csv"), "w", newline="", encoding="utf-8") as f:
    f.write(HEADER)
    f.write("time_us,count\n")
    for ti, ci in zip(t3, count):
        f.write(f"{ti * 1e6:.0f},{ci}\n")
print("Wrote SYNTHETIC_encoder_raw.csv")
