# pico-motor-pid

A small motor that controls itself. A Raspberry Pi Pico 2 reads how fast and
where the motor's shaft is, compares that with what you asked for, and
corrects the motor's power 1,000 times a second until it matches.

The firmware is **bare-metal embedded C** on the RP2350 microcontroller: no
Arduino and no libraries for the hard parts. The motor driver, encoder decoder,
PID controller and command parser are written from the chip's datasheet.

## What it does

- **Speed control:** type `speed 120` on the laptop and the motor spins at
  120 RPM and stays there, even if you slow the shaft with your fingers.
- **Position control:** type `pos 90` and the shaft turns exactly 90° and
  holds that angle. Push it away and it springs back.
- **Logging:** every run is saved as a CSV file, stored in a **SQLite
  database** with its settings and results, plotted, and measured (how fast it
  reacts, how much it overshoots, how long it takes to settle). SQL queries
  compare runs, e.g. "which gains gave the least overshoot?"

## How it works

```
 laptop ──USB──► Pico 2 ──signals──► motor driver ──power──► motor
   ▲               ▲                                          │
   │               └──────────── encoder pulses ◄─────────────┘
   └── CSV logs
```

1. **The Pico** (a small microcontroller board) runs my C code.
2. **The motor driver** (TB6612FNG) is a set of electronic switches. The Pico
   can't power a motor directly, so it tells the driver how hard and which way
   to push, and the driver switches the battery power to the motor.
3. **The motor** (N20 gear motor) has an **encoder** on its back: a sensor
   that sends pulses as the shaft turns. Counting the pulses tells the Pico the
   exact angle and speed.
4. **The control loop** runs every 1 ms: read the encoder, compare with the
   target, and adjust the motor power using a **PID controller** (a standard
   formula that reacts to how far off it is, how long it's been off, and how
   fast the error is changing).
5. **The laptop** sends commands over USB and records what happens. Python
   scripts turn the recordings into plots and numbers, and store every run in
   a SQLite database for SQL queries.

## Embedded C focus

The core of the project is the C firmware running on the microcontroller:

| What | How it's done in C |
|---|---|
| Motor power | Configures the RP2350's PWM hardware directly (clock divider and counter wrap) for a 20 kHz signal, and drives the TB6612FNG's direction and standby pins |
| Reading the encoder | GPIO **interrupts** first: a short interrupt handler counts each edge, with shared state marked `volatile` and read safely from the main code |
| Reading the encoder, faster | A **PIO** program: the RP2350's small programmable state machines count the edges in hardware, with no CPU load and no missed pulses |
| Fixed timing | A hardware **timer** runs the control loop every 1 ms. A GPIO pin toggles each tick so the real timing and jitter can be measured on a logic analyzer |
| Control | A discrete PID controller in plain C: output limits, anti-windup and a filtered derivative, using fixed `dt` |
| Commands | A non-blocking serial parser: reads one character at a time into a fixed-size buffer, so the control loop never waits for input |
| Code structure | One module per job with a small header API (`motor.h`, `encoder.h`, `pid.h`, `serial_cmd.h`), no dynamic memory allocation, no blocking calls in the loop, built with CMake |

Later extensions add more embedded C: an I2C display driver written from the
SSD1306 datasheet, SPI communication with a microSD card, UART, FreeRTOS tasks,
and unit tests for the PID code.

## Parts

Raspberry Pi Pico 2, TB6612FNG motor driver, N20 6 V gear motor with encoder,
4×AA battery pack, breadboard and jumper wires. About $48 CAD, no soldering.

- Full parts list with links: [BOM.md](BOM.md)
- Wiring and safety: [docs/wiring.md](docs/wiring.md)
- Step-by-step roadmap: [PLAN.md](PLAN.md)

## Code layout

| File | What it does |
|---|---|
| `firmware/main.c` | Starts everything and runs the 1 ms control loop |
| `firmware/motor.c` | Sets the motor's power and direction |
| `firmware/encoder.c` | Counts encoder pulses and turns them into angle and speed |
| `firmware/pid.c` | The PID controller |
| `firmware/serial_cmd.c` | Reads commands typed on the laptop |
| `tools/` | Python scripts to log, plot and measure runs, and a SQLite run database |

## Planned extras (after the main project works)

A small screen showing live speed (I2C), logging to a microSD card (SPI),
serial output on a second port (UART), running the code on FreeRTOS and
comparing the timing, a Verilog version of the encoder counter, and a custom
circuit board designed in KiCad. Details in [PLAN.md](PLAN.md).

## Results

All values come from real measurements in [`data/`](data/), written by
`tools/analyze_step.py` or measured by hand as described. **TBD** = not measured yet.

<!-- STATS:START -->
| Metric | Value | Data | How it's measured |
|---|---|---|---|
| Encoder resolution (counts / output-shaft rev) | TBD | - | Turn the shaft 10 full turns by hand, read the count |
| Max no-load speed (RPM) | TBD | - | Duty-cycle sweep at 100 % duty, 4×AA |
| Control loop rate | TBD | - | GP15 toggle period on the logic analyzer |
| Control loop timing jitter | TBD | - | Spread of GP15 toggle periods on the logic analyzer |
| Control loop timing jitter (FreeRTOS, Phase 5) | TBD | - | Same GP15 measurement after the FreeRTOS port |
| Speed step: rise time (10-90%) | TBD | - | `analyze_step.py --kind speed` |
| Speed step: overshoot | TBD | - | `analyze_step.py --kind speed` |
| Speed step: settling time (2%) | TBD | - | `analyze_step.py --kind speed` |
| Speed step: steady-state error | TBD | - | `analyze_step.py --kind speed` |
| Position step (90 deg): overshoot | TBD | - | `analyze_step.py --kind position` |
| Position step (90 deg): settling time (2%) | TBD | - | `analyze_step.py --kind position` |
| Position step (90 deg): steady-state error | TBD | - | `analyze_step.py --kind position` (degrees) |
| Disturbance recovery time | TBD | - | Time back within 2 % after loading the shaft |
| Project cost | TBD | - | Actual spend; [BOM.md](BOM.md) estimate is ≈ $48 CAD |
<!-- STATS:END -->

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
