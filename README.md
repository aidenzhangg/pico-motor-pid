# pico-motor-pid

[![CI](../../actions/workflows/ci.yml/badge.svg)](../../actions/workflows/ci.yml)

A small motor that controls itself. A Raspberry Pi Pico 2 measures how fast
the motor's shaft is turning, compares that with what you asked for, and
corrects the motor's power 1,000 times a second until it matches.

The firmware is **bare-metal embedded C** on the RP2350 microcontroller: no
Arduino and no libraries for the hard parts. The motor driver, encoder decoder,
controller and command parser are written from the chip's datasheet.

![The motor turning a tape flag as its power is raised in steps](docs/img/speed_sweep.gif)

*Part of the top speed test, with the power raised in steps. The motor reached
313 RPM at full power.*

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
- **Automated bench test:** one Python script runs a duty sweep, speed steps and
  position steps on the real board, saves the results, and always stops the motor.
- **Tests without hardware:** the same C files run on a computer against a
  simulated motor, on every push.
- **Position control** (second release): type `pos 90` and the shaft turns to
  90° and holds it.

## Where it stands

Working on the real board. These numbers are with no load on the motor:

- **Speed control** at 30, 60, 120 and 180 RPM, with the average speed within
  0.2 RPM of the target in the test runs.
- **Encoder:** 1441 counts per turn of the output shaft (18732 counts over 13 turns).
- **Speed window:** 20 ms, chosen from a recording at about 49 RPM. It halves the
  jumpiness of a 10 ms window (1.9 to 1.0 RPM) for about 5 ms more delay.
- **PI gains:** picked from 19 short runs with four pairs of gains. The 2%
  settling time at 120 RPM went from 0.85 s to 0.31 s.
- **Top speed:** 313 RPM at full power.

![The motor turning a tape flag at 120 RPM](docs/img/speed_demo.gif)

*The controller running the motor at 120 RPM. The tape flag shows the shaft turning.*

![Speed before and after tuning, at 30 and 120 RPM](docs/img/speed_tuning.png)

*Before and after tuning. The 30 RPM graph shows the worse of two runs with the
starting gains, where the motor stuck and then overshot. The tuned gains started
cleanly 5 times out of 5.*

**Load test, in progress.** The first good lift used a fixed 38.5% power with no
speed control. The load was five Canadian quarters, about 22 g (4.4 g each), not
counting the thread and the small plastic bag.

![Motor speed during the first lift: a dip when the thread goes tight, then about 97 RPM](docs/img/load_lift_fixed_power.png)

What the recording shows:

- **Before the lift:** about 121 RPM for a moment, while the thread was loose.
- **Thread goes tight:** the speed drops to 23 RPM, then climbs to about 97 RPM in 0.1 s.
- **While lifting:** 97.5 RPM on average, about 20% slower. It stays there for the
  remaining 3.7 s and never gets back to 121 RPM.

The power is fixed, so nothing makes up for the extra work of lifting. The speed
settles lower and stays there. A PI controller should see that error and add power
until the speed is back on target. The same lift with PI control is the next test.

*This is one run, and the motor was only at full speed for about 0.2 s before the
load, so the 20% is an early figure. The load test rows below stay empty until
both lifts are done.*

**Loop timing:** the control loop runs every 1000.05 µs, measured on a logic
analyzer. The control code takes 1.65 µs of that, or about 12 µs with logging on, so
it uses about 1% of the time available.

![Logic analyzer capture: a short pulse on GP15 every 1 ms](docs/img/loop_timing.png)

*Each pulse is one run of the control code, here with logging on. Measured with the
PI controller running but the motor not turning, so there were no encoder interrupts.*

Not tested on the board yet: position control and the extensions below.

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
| Code structure | One module per job with a small header API (`motor.h`, `encoder.h`, `pid.h`, `control.h`, `serial_cmd.h`), no dynamic memory allocation, no blocking calls in the loop, built with CMake |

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
| `firmware/main.c` | Starts everything: a 1 ms timer for the control loop, and a main loop for the rest |
| `firmware/control.c` | The control loop: measure, decide, drive. Also stops the motor if it jams |
| `firmware/app.c` | Handles commands, prints the log, updates the display |
| `firmware/motor.c` | Sets the motor's power and direction |
| `firmware/encoder.c` | Counts encoder pulses and turns them into speed and angle |
| `firmware/pid.c` | The PI(D) controller |
| `firmware/serial_cmd.c` | Reads commands typed on the laptop |
| `firmware/main_freertos.c` | The same program run by FreeRTOS tasks |
| `tests/` | Unit tests and a simulated motor, run on a computer ([details](tests/README.md)) |
| `hdl/` | The encoder decoder in Verilog, with a testbench ([details](hdl/README.md)) |
| `tools/` | Python scripts to log, plot and measure runs, analyse the load test and speed estimators, and a SQLite run database |

## Extensions

The code for these is written, but not yet tried on the board. Each one is off
until you turn it on when building:

| Extension | CMake option |
|---|---|
| Count encoder edges with **PIO** instead of interrupts | `-DENCODER_USE_PIO=ON` |
| Copy the log to a **UART** port | `-DENABLE_UART=ON` |
| Status on an SSD1306 display over **I2C** | `-DENABLE_OLED=ON` |
| Log to a microSD card over **SPI** (prepare the card with `tools/sd_log.py`) | `-DENABLE_SD=ON` |
| **FreeRTOS** version, built next to the normal one | `-DFREERTOS_KERNEL_PATH=<folder>` |

Still to do: a KiCad board. Details in [PLAN.md](PLAN.md).

## Results

All values come from real measurements in [`data/`](data/), written by the
scripts in `tools/` or measured on the logic analyzer as described.
**TBD** = not measured yet. Only the load test is
left. Position control and FreeRTOS get their own rows once they
run on the board.

<!-- STATS:START -->
| Metric | Value | Data | How it's measured |
|---|---|---|---|
| Encoder resolution (counts / output-shaft rev) | 1441 | - | 18732 counts over 13 turns, with the turns counted on video |
| Max no-load speed (RPM) | 313 | [20261228_144736_duty_sweep.csv](data/20261228_144736_duty_sweep.csv) | Duty-cycle sweep at 100 % duty, 4×AA |
| Load test: speed drop, open loop | TBD | - | `analyze_load.py`: fixed duty, same load |
| Load test: speed drop, PI | TBD | - | `analyze_load.py`: PI at the same target, same load |
| Load test: max dip, PI | TBD | - | `analyze_load.py` |
| Load test: PI recovery time (2%) | TBD | - | `analyze_load.py` |
| Speed estimator: noise at low RPM, 1 ms window | ±15.4 RPM | [20261226_174022_raw_duty_20_to_40.csv](data/20261226_174022_raw_duty_20_to_40.csv) | `compare_speed_estimators.py` on one encoder trace |
| Speed estimator: noise at low RPM, chosen window | ±1.0 RPM (20 ms window, +11.3 ms lag) | [20261226_174022_raw_duty_20_to_40.csv](data/20261226_174022_raw_duty_20_to_40.csv) | `compare_speed_estimators.py --chosen` |
| Control loop period (mean) | 1000.05 µs | [off](data/20261229_gp15_pi_log_off.sr), [on](data/20261229_gp15_pi_log_on.sr) | `analyze_timing.py`: GP15 rising-edge spacing on the logic analyzer |
| Control loop jitter, logging off / on | 0.08 / 0.12 µs | [off](data/20261229_gp15_pi_log_off.sr), [on](data/20261229_gp15_pi_log_on.sr) | `analyze_timing.py`: longest minus shortest period (one sample is 0.04 / 0.125 µs) |
| Control code execution time, logging off / on | 1.65 / 12.3 µs (longest 1.67 / 14.2) | [off](data/20261229_gp15_pi_log_off.sr), [on](data/20261229_gp15_pi_log_on.sr) | `analyze_timing.py`: GP15 pulse width |
| Speed step: rise time (10-90%) | 90 ms | [20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv](data/20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv) | `analyze_step.py --kind speed` |
| Speed step: overshoot | 0.6 % | [20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv](data/20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv) | `analyze_step.py --kind speed` |
| Speed step: settling time (2%) | 309 ms | [20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv](data/20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv) | `analyze_step.py --kind speed` |
| Speed step: steady-state error | -0.0 RPM (0.0 % of step) | [20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv](data/20261226_174437_hil_tune_kp0.006_ki0.08_120rpm_1.csv) | `analyze_step.py --kind speed` |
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
(any baud rate) and type `help`. The commands are:

| Command | What it does |
|---|---|
| `duty 0.5` | fixed power, from -1 to 1 |
| `speed 120` | hold a speed in RPM (`speed 0` stops) |
| `pos 90` | turn to an angle and hold it |
| `zero` | call the current angle 0 |
| `gains 0.006 0.08 0` | set P, I and D for the mode in use |
| `log on`, `log raw`, `log off` | stream CSV |
| `stop` | motor off |
| `help` | list the commands and the current state |

`speed` and `pos` need `ENCODER_COUNTS_PER_REV` in `firmware/encoder.h`. It is
set to the value measured on this motor (1441); measure it again for a different motor.

### 4. Run the tests (no board needed)

```powershell
cmake -S tests -B tests/build -G Ninja
```

```powershell
cmake --build tests/build
```

```powershell
ctest --test-dir tests/build --output-on-failure
```

This needs a C compiler for your computer (such as gcc), as well as the Arm one.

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

### Automated bench test

With the motor wired up and nothing on the shaft, this runs a duty sweep, speed
steps to 60, 120 and 180 RPM, and 90° position steps. It saves every run to
`data/` and the database, then fills in the results it measured:

```powershell
python tools/run_hil_suite.py --port COM5 --notes "4xAA at 6.1 V, no load"
```

It sends `speed 0` and `stop` however it ends, including Ctrl+C. If the USB cable
comes out, that can't reach the board, so switch off the battery pack.

### Load test and speed estimators

Compare an open-loop run and a PI run under the same load (writes the Load test rows and `docs/img/load_test.png`):

```powershell
python tools/analyze_load.py --open data/<open>.csv --pi data/<pi>.csv
```

Record a raw encoder trace (`time_us,count`):

```powershell
python tools/log_serial.py --port COM5 --name enc_raw --raw --duration 5 --send "duty 0.1" --send "log raw"
```

Compare speed-estimate windows on it; `--chosen` writes the README rows once you've picked a window:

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
│   ├── main.c             bare-metal entry point
│   ├── main_freertos.c    FreeRTOS entry point (+ FreeRTOSConfig.h)
│   ├── app.c/.h           commands, logging, display
│   ├── control.c/.h       the 1 kHz control loop
│   ├── motor.c/.h         PWM + TB6612FNG driver
│   ├── encoder.c/.h       quadrature decoding (+ quadrature.h, .pio)
│   ├── pid.c/.h           PID with anti-windup
│   ├── serial_cmd.c/.h    USB serial commands
│   ├── uart_telemetry.c/.h
│   ├── oled.c/.h          SSD1306 display
│   └── sd_card.c/.h, sd_log.c/.h
├── tests/                 unit tests + simulated motor
├── tools/                 Python: logging, plotting, analysis
│   ├── log_serial.py
│   ├── plot_step.py
│   ├── analyze_step.py
│   ├── analyze_load.py    open loop vs PI load test
│   ├── analyze_sweep.py   speed at each power level, top speed
│   ├── analyze_timing.py  loop period and execution time from PulseView files
│   ├── compare_speed_estimators.py
│   ├── run_hil_suite.py   automated bench test on the board
│   ├── sd_log.py          prepare / read the microSD card
│   ├── runs_db.py         SQLite run database + SQL queries
│   ├── requirements.txt
│   └── test_data/         SYNTHETIC data for testing the scripts only
├── hdl/                   Verilog decoder + testbench
├── .github/workflows/     CI: firmware, tests, Verilog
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
