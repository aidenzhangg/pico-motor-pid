# pico-motor-pid

A small motor that controls itself. A Raspberry Pi Pico 2 measures how fast
the motor's shaft is turning, compares that with what you asked for, and
corrects the motor's power 1,000 times a second until it matches.

The firmware is **bare-metal embedded C** on the RP2350 microcontroller: no
Arduino and no libraries for the hard parts. The motor driver, encoder decoder,
controller and command parser are written from the chip's datasheet.

**The question it answers:** how much does the motor's speed drop when it has
to lift a weight, and how quickly does the controller bring it back?

## What it does

- **Speed control:** type `speed 120` on the laptop and the motor spins at
  120 RPM and holds it.
- **Load test:** a small spool on the shaft lifts a known weight. The same test
  runs twice: once with a fixed motor power (no feedback) and once with the
  PI controller on. One plot shows both, so you can see what feedback does.
- **A measured design decision:** the speed is calculated by counting encoder
  pulses over a time window. Counting over 1 ms reacts fast but is jumpy at low
  speed; a longer window is smooth but slower to notice changes. Both are
  measured on the same recording, and the controller uses the window the data
  supports.
- **Timing proof:** a pin goes high while the control code runs, so a logic
  analyzer shows exactly how long it takes and how regular the 1 ms loop is,
  with logging off and on.
- **Logging:** every run is saved as a CSV file, stored in a **SQLite
  database** with its settings and results, plotted, and measured. SQL queries
  compare runs, e.g. "which gains gave the least overshoot?"
- **Position control** (second release): type `pos 90` and the shaft turns to
  90° and holds it.

## How it works

```
 laptop ──USB──► Pico 2 ──signals──► motor driver ──power──► motor ──► spool + weight
   ▲               ▲                                          │
   │               └──────────── encoder pulses ◄─────────────┘
   └── CSV logs → SQLite + plots
```

1. **The Pico** (a small microcontroller board) runs my C code.
2. **The motor driver** (TB6612FNG) is a set of electronic switches. The Pico
   can't power a motor directly, so it tells the driver how hard and which way
   to push, and the driver switches the battery power to the motor.
3. **The motor** (N20 gear motor) has an **encoder** on its back: a sensor
   that sends pulses as the shaft turns. Counting the pulses tells the Pico the
   speed and angle.
4. **The control loop** runs every 1 ms: read the encoder, compare with the
   target, and adjust the motor power with a **PI controller** (it reacts to
   how far off the speed is, and to how long it has been off). A derivative
   term is added only if the data shows a problem it would fix.
5. **The laptop** sends commands over USB and records what happens. Python
   scripts turn the recordings into plots and numbers, and store every run in
   a SQLite database for SQL queries.

## Embedded C focus

The core of the project is the C firmware running on the microcontroller:

| What | How it's done in C |
|---|---|
| Motor power | Configures the RP2350's PWM hardware directly (clock divider and counter wrap) for a 20 kHz signal, and drives the TB6612FNG's direction and standby pins |
| Reading the encoder | GPIO **interrupts**: a short interrupt handler counts each edge, with shared state marked `volatile` and read safely from the main code |
| Speed estimation | Counts over a time window. The window length is a measured trade-off between noise and delay, chosen from data |
| Fixed timing | A hardware **timer** runs the control loop every 1 ms. A GPIO pin is high while the control code runs, so execution time and loop period are measured on a logic analyzer |
| Control | A discrete PI controller in plain C with output limits and anti-windup, using a fixed `dt` |
| Commands | A non-blocking serial parser: reads one character at a time into a fixed-size buffer, so the control loop never waits for input |
| Code structure | One module per job with a small header API (`motor.h`, `encoder.h`, `pid.h`, `serial_cmd.h`), no dynamic memory allocation, no blocking calls in the loop, built with CMake |

## Parts

Raspberry Pi Pico 2, TB6612FNG motor driver, N20 6 V gear motor with encoder,
4×AA battery pack, breadboard and jumper wires, plus a spool and a known weight
for the load test (household items). No soldering.

- Full parts list with links: [BOM.md](BOM.md)
- Wiring and safety: [docs/wiring.md](docs/wiring.md)
- Step-by-step roadmap: [PLAN.md](PLAN.md)

## Code layout

| File | What it does |
|---|---|
| `firmware/main.c` | Starts everything and runs the 1 ms control loop |
| `firmware/motor.c` | Sets the motor's power and direction |
| `firmware/encoder.c` | Counts encoder pulses and turns them into speed and angle |
| `firmware/pid.c` | The PI(D) controller |
| `firmware/serial_cmd.c` | Reads commands typed on the laptop |
| `tools/` | Python scripts to log, plot and measure runs, analyse the load test and speed estimators, and a SQLite run database |

## After version one

Position control, then host-side unit tests (encoder transitions, output
saturation, anti-windup) with CI. Then the extensions: PIO encoder decoding, a
UART telemetry port, an I2C display driver written from the SSD1306 datasheet,
SPI logging to a microSD card, a FreeRTOS port with a timing comparison, a
Verilog encoder decoder with a self-checking testbench, and a KiCad board.
Details in [PLAN.md](PLAN.md).

## Results

All values come from real measurements in [`data/`](data/), written by the
scripts in `tools/` or measured on the logic analyzer as described.
**TBD** = not measured yet.

<!-- STATS:START -->
| Metric | Value | Data | How it's measured |
|---|---|---|---|
| Encoder resolution (counts / output-shaft rev) | TBD | - | Turn the shaft 10 full turns by hand, read the count |
| Max no-load speed (RPM) | TBD | - | Duty-cycle sweep at 100 % duty, 4×AA |
| Load test: speed drop, open loop | TBD | - | `analyze_load.py`: fixed duty, same load |
| Load test: speed drop, PI | TBD | - | `analyze_load.py`: PI at the same target, same load |
| Load test: max dip, PI | TBD | - | `analyze_load.py` |
| Load test: PI recovery time (2%) | TBD | - | `analyze_load.py` |
| Speed estimator: noise at low RPM, 1 ms window | TBD | - | `compare_speed_estimators.py` on one encoder trace |
| Speed estimator: noise at low RPM, chosen window | TBD | - | `compare_speed_estimators.py --chosen` |
| Control loop period (mean) | TBD | - | GP15 rising-edge spacing on the logic analyzer |
| Control loop jitter, logging off | TBD | - | Spread of GP15 periods |
| Control loop jitter, logging on | TBD | - | Spread of GP15 periods |
| Control code execution time, logging off | TBD | - | GP15 pulse width |
| Control code execution time, logging on | TBD | - | GP15 pulse width |
| Speed step: rise time (10-90%) | TBD | - | `analyze_step.py --kind speed` |
| Speed step: overshoot | TBD | - | `analyze_step.py --kind speed` |
| Speed step: settling time (2%) | TBD | - | `analyze_step.py --kind speed` |
| Speed step: steady-state error | TBD | - | `analyze_step.py --kind speed` |
| Position step (90 deg): overshoot | TBD | - | `analyze_step.py --kind position` (second release) |
| Position step (90 deg): settling time (2%) | TBD | - | `analyze_step.py --kind position` |
| Position step (90 deg): steady-state error | TBD | - | `analyze_step.py --kind position` (degrees) |
| Control loop jitter (FreeRTOS, Phase 5) | TBD | - | Same GP15 measurement after the FreeRTOS port |
<!-- STATS:END -->

## Design decision the data changed

<!-- After Phase 2/3: what you expected, what the data showed, what you changed. -->


## Build and flash

### 1. Install the toolchain (Windows)

The easiest route is VS Code with the official **Raspberry Pi Pico** extension
(`raspberry-pi.raspberry-pi-pico`). It downloads the Pico SDK (2.x, needed for the
RP2350), the Arm GCC toolchain, CMake, Ninja and picotool into `%USERPROFILE%\.pico-sdk`.

1. Install the extension, open the Raspberry Pi Pico panel, choose **Import Project**,
   and select the `firmware/` folder. Pick the latest SDK and board **pico2**.
2. Click **Compile** in the status bar. The output is `firmware/build/motor_pid.uf2`.

### 2. Command-line build (any OS)

With `PICO_SDK_PATH` set and `cmake`, `ninja` and `arm-none-eabi-gcc` on your PATH:

```powershell
cmake -S firmware -B firmware/build -G Ninja
```

```powershell
cmake --build firmware/build
```

The board is set to `pico2` in `firmware/CMakeLists.txt`.

### 3. Flash

1. Hold **BOOTSEL** on the Pico 2 and plug in USB. A drive called `RP2350` appears.
2. Copy `firmware/build/motor_pid.uf2` onto it. The board reboots and runs it.

```powershell
Copy-Item firmware\build\motor_pid.uf2 D:\
```

(Replace `D:\` with the RP2350 drive letter.) Then open the serial port
(any baud rate) to see the `# alive` heartbeat.

## Logging, plotting and updating the stats

Set up Python once:

```powershell
python -m venv .venv
```

```powershell
.venv\Scripts\Activate.ps1
```

```powershell
pip install -r tools/requirements.txt
```

Find the port, then log a run (the firmware streams `time_ms,setpoint,measured,output`):

```powershell
python tools/log_serial.py --list
```

```powershell
python tools/log_serial.py --port COM5 --name speed_step_pi --duration 3 --send "log on" --send "speed 120"
```

Plot it (saves `docs/img/<name>.png`):

```powershell
python tools/plot_step.py data/<file>.csv --units RPM
```

Compute the stats and write them into the Results table above:

```powershell
python tools/analyze_step.py data/<file>.csv --kind speed
```

Use `--kind position` for the 90° step, `--no-readme` to only print the numbers,
and `--reset` to set every stat back to TBD. Files in `tools/test_data/` are
**synthetic** and only for testing the scripts.

### Load test and speed estimators

Compare an open-loop run and a PI run under the same load (writes the Load test rows and `docs/img/load_test.png`):

```powershell
python tools/analyze_load.py --open data/<open>.csv --pi data/<pi>.csv
```

Compare speed-estimate windows on one raw encoder trace (`time_us,count`); `--chosen` writes the README rows once you've picked a window:

```powershell
python tools/compare_speed_estimators.py data/<raw>.csv --cpr <counts per rev> --steady 0.5 2.5 --step 2.5 4.0
```

### SQL run database

Add each run to `data/runs.db` (SQLite) with the gains and notes you used:

```powershell
python tools/runs_db.py add data/<file>.csv --kind speed --kp 0.01 --ki 0.2 --notes "4xAA at 6.1 V"
```

List every run with its results:

```powershell
python tools/runs_db.py list
```

Compare runs with SQL (tables `runs`, `samples`, `metrics`, and the view `run_summary`):

```powershell
python tools/runs_db.py query "SELECT name, kp, ki, kd, overshoot_pct, settling_s FROM run_summary WHERE kind = 'speed' ORDER BY overshoot_pct"
```

Queries are read-only. `export <id>` writes a run back to CSV and `delete <id>`
removes one. The database file is rebuilt from the CSVs, so it isn't committed.

## Build log

Progress notes, problems and fixes: [BUILD_LOG.md](BUILD_LOG.md). Roadmap: [PLAN.md](PLAN.md).

## What I learned

<!-- To be written. -->

## Repo layout

```
pico-motor-pid/
├── firmware/              C firmware (Pico SDK, board pico2)
│   ├── CMakeLists.txt
│   ├── pico_sdk_import.cmake
│   ├── main.c             init + 1 kHz control loop
│   ├── motor.c/.h         PWM + TB6612FNG driver
│   ├── encoder.c/.h       quadrature decoding (IRQ / PIO)
│   ├── pid.c/.h           PID with anti-windup
│   └── serial_cmd.c/.h    USB serial commands
├── tools/                 Python: logging, plotting, analysis
│   ├── log_serial.py
│   ├── plot_step.py
│   ├── analyze_step.py
│   ├── analyze_load.py    open loop vs PI load test
│   ├── compare_speed_estimators.py
│   ├── runs_db.py         SQLite run database + SQL queries
│   ├── requirements.txt
│   └── test_data/         SYNTHETIC data for testing the scripts only
├── hdl/                   Verilog decoder + testbench (Phase 5, planned)
├── hardware/              KiCad schematic and PCB (Phase 5, planned)
├── data/                  real logged CSVs (+ runs.db, not committed)
├── docs/
│   ├── wiring.md
│   └── img/               plots and screenshots
├── BOM.md / BOM.csv
├── PLAN.md
├── BUILD_LOG.md
└── LICENSE                copyright notice
```

## Copyright

© 2026. All rights reserved.
