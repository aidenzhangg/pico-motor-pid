# pico-motor-pid

Closed-loop DC motor controller on a Raspberry Pi Pico 2 (RP2350), written in C
with the Pico SDK. It drives an N20 gear motor through a TB6612FNG H-bridge,
reads its quadrature encoder (GPIO interrupts, then PIO), and runs speed and
position PID control at a fixed 1 kHz with anti-windup. Commands arrive over
USB serial and every run can be logged to CSV and plotted. I'm building it to
learn bare-metal embedded programming and feedback control on real hardware:
writing the drivers myself, measuring with a logic analyzer, and backing every
claim with data.

## Demo

> 🎬 Demo video: *coming in Phase 4*

## Features

- [ ] Hand-written PWM motor drive (20 kHz) through a TB6612FNG
- [ ] Quadrature encoder decoding with GPIO interrupts
- [ ] Quadrature encoder decoding with a PIO state machine
- [ ] USB serial command interface
- [ ] CSV logging + Python plotting and step-response analysis
- [ ] Speed PID at 1 kHz with anti-windup
- [ ] Position PID (90° step and hold)
- [ ] Disturbance rejection test
- [x] Repo scaffold, build system and analysis tools

Extensions (Phase 5, see [PLAN.md](PLAN.md)):

- [ ] Unit tests for the PID controller + CI on GitHub Actions (Linux)
- [ ] UART telemetry, decoded on the logic analyzer
- [ ] I2C OLED status display (SSD1306 driver written from the datasheet)
- [ ] SPI microSD data logging (raw SD commands, then FatFs)
- [ ] FreeRTOS port, with a bare-metal vs RTOS loop-jitter comparison
- [ ] Verilog quadrature decoder, verified against real captured encoder signals
- [ ] KiCad carrier PCB (schematic, layout, DRC, 3D render)

## Hardware

Pico 2 H, TB6612FNG driver module, N20 6 V gear motor with Hall quadrature
encoder, 4×AA motor supply, breadboard. Phase 5 adds a 0.96" I2C OLED and a
microSD card module (SPI). Estimated project cost ≈ $48 CAD (budget: under $50).

- Parts and prices: [BOM.md](BOM.md)
- Pinout and safety notes: [docs/wiring.md](docs/wiring.md)

## Firmware architecture

| Module | Responsibility |
|---|---|
| `main.c` | Init, the 1 kHz control tick, main loop (commands + logging) |
| `motor.c/.h` | PWM generation and TB6612FNG direction/brake/standby control |
| `encoder.c/.h` | Quadrature decoding (IRQ or PIO backend), counts → degrees / RPM |
| `pid.c/.h` | Discrete PID with output clamping, anti-windup and filtered derivative |
| `serial_cmd.c/.h` | Non-blocking line reader and command parser over USB CDC |
| *Phase 5:* `oled`, `sdlog`, `uart_telemetry` | I2C display driver, SPI microSD logging, UART telemetry |

**Control loop:** a repeating timer fires every 1 ms. Each tick toggles GP15
(timing probe), reads the encoder, computes speed or position, runs
`pid_update()`, and writes the new duty with `motor_set()`. The tick never
prints; the main loop handles serial commands and streams the latest
`time_ms,setpoint,measured,output` sample when logging is on.

## Skills this project covers

| Skill | Where |
|---|---|
| Embedded C on a microcontroller (GPIO, PWM, timers, interrupts) | `firmware/` |
| PIO state machines (programmable hardware) | encoder decoding |
| Feedback control (PID, anti-windup) | speed and position loops |
| Communication protocols: USB CDC, UART, I2C, SPI | serial commands, telemetry, OLED, microSD |
| RTOS (FreeRTOS tasks, queues, priorities) | Phase 5 port |
| Lab tools: logic analyzer, multimeter | PWM, encoder, protocol and timing captures |
| Python for test automation and data analysis | `tools/` |
| Unit testing + CI on Linux | Phase 5 (GitHub Actions) |
| Verilog + simulation testbench | Phase 5 (`hdl/`) |
| PCB design (KiCad) | Phase 5 (`hardware/`) |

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

## Build log

Progress notes, problems and fixes: [BUILD_LOG.md](BUILD_LOG.md). Roadmap: [PLAN.md](PLAN.md).

## What I learned

<!-- To be written by Aiden. -->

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
│   ├── requirements.txt
│   └── test_data/         SYNTHETIC data for testing the scripts only
├── hdl/                   Verilog decoder + testbench (Phase 5, planned)
├── hardware/              KiCad schematic and PCB (Phase 5, planned)
├── data/                  real logged CSVs
├── docs/
│   ├── wiring.md
│   └── img/               plots and screenshots
├── BOM.md / BOM.csv
├── PLAN.md
├── BUILD_LOG.md
└── LICENSE                MIT
```

## License

MIT © 2026 Aiden Zhang. See [LICENSE](LICENSE).
