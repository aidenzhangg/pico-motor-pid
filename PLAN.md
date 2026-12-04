# Plan

Four phases. Tick boxes as you go and write notes in [BUILD_LOG.md](BUILD_LOG.md).

## Phase 1: Bring-up

- [ ] Install the Pico SDK toolchain; build and flash the blink + serial heartbeat
- [ ] See the heartbeat in a serial terminal over USB
- [ ] Write the PWM driver by hand (`motor.c`): pick TOP and the clock divider for 20 kHz
- [ ] Check PWM frequency and duty cycle on the logic analyzer (save a screenshot to `docs/img/`)
- [ ] Wire the TB6612FNG (logic first, then motor power), following `docs/wiring.md`
- [ ] Open-loop motor: forward, reverse, brake, coast
- [ ] Serial command parser (`serial_cmd.c`): `duty`, `stop`, `help`

**Done when:** a serial command (`duty 0.5`) sets the motor speed.

## Phase 2: Sensing

- [ ] Look at encoder A/B on the logic analyzer while turning the shaft by hand
- [ ] Encoder decoding with GPIO interrupts (`encoder.c`, `ENCODER_USE_PIO 0`)
- [ ] Measure counts per output-shaft revolution (README stat)
- [ ] Encoder decoding with PIO (`quadrature_encoder.pio`, `ENCODER_USE_PIO 1`)
- [ ] Compare IRQ vs PIO at max speed (error count, CPU load)
- [ ] CSV logging (`log on`/`log off`) + `tools/log_serial.py`
- [ ] Add every logged run to the SQLite database (`tools/runs_db.py add`), with notes (battery voltage, load)
- [ ] RPM vs duty-cycle sweep → plot; record max no-load RPM (README stat)
- [ ] Open-loop step response → plot with `tools/plot_step.py`

**Done when:** both plots (RPM vs duty sweep, open-loop step) exist in `docs/img/`.

## Phase 3: Control

- [ ] 1 kHz control tick with a repeating timer; toggle GP15 each tick
- [ ] Measure loop rate and jitter on the logic analyzer (README stat)
- [ ] Speed PID (`pid.c`) with output clamping and anti-windup
- [ ] Speed step response → `tools/analyze_step.py --kind speed`
- [ ] Compare P vs PI vs PID on the same step (one plot each, note gains)
- [ ] Store each tuning run with its gains in the database; use SQL to find the gains with the best overshoot/settling trade-off
- [ ] Position control (counts → degrees), 90° step → `tools/analyze_step.py --kind position`
- [ ] Disturbance test: grab/load the shaft, measure recovery time (README stat)

**Done when:** a 90° command holds position and the motor recovers from a disturbance.

## Phase 4: Showcase

- [ ] All README stats filled from real data in `data/` (no TBDs left that can be measured)
- [ ] Plots in `docs/img/` and embedded in the README
- [ ] Wiring diagram image (photo or drawn) in `docs/`
- [ ] Logic-analyzer screenshots: PWM, encoder A/B, loop timing
- [ ] 60–90 s demo video, linked at the top of the README
- [ ] "What I learned" section written
- [ ] Link the repo from my portfolio site

## Phase 5: Extensions (after Phase 4)

Each step adds a skill that embedded and hardware co-op postings commonly ask for,
and each ends with something measured or shown. Do them in order.

### 5.1 Unit tests + CI (C testing, Linux, GitHub Actions)

- [ ] Host-side unit tests for `pid.c`, compiled with gcc on the laptop: P-only step, output clamping, anti-windup, reset
- [ ] GitHub Actions workflow on Ubuntu: build the firmware with the Pico SDK, run the unit tests, run `tools/` on the synthetic data
- [ ] CI status badge at the top of the README

**Done when:** every push builds the firmware and runs the tests automatically.

### 5.2 UART

- [ ] Hardware UART0 on GP0 (TX) / GP1 (RX) at 115200 baud, streaming the same CSV telemetry as USB
- [ ] Decode the bytes with the logic analyzer (PulseView UART decoder) and save a screenshot

**Done when:** the logic analyzer decodes the same lines you see over USB.

### 5.3 I2C: OLED status display

- [ ] SSD1306 0.96" OLED on I2C0: GP4 (SDA), GP5 (SCL), 400 kHz
- [ ] Write the driver yourself from the SSD1306 datasheet: init sequence, framebuffer, simple text
- [ ] Show mode, setpoint, measured value and gains, updated about 10 times a second
- [ ] Decode I2C on the logic analyzer (address, ACKs), save a screenshot
- [ ] Re-measure control-loop jitter: the display must not disturb the 1 kHz loop

**Done when:** the display updates live and loop jitter is unchanged (with numbers).

### 5.4 SPI: microSD data logging

- [ ] microSD module on SPI1: GP10 (SCK), GP11 (MOSI), GP12 (MISO), GP13 (CS)
- [ ] Raw SPI first: initialise the card (CMD0, CMD8, ACMD41) and read one block, from the SD spec
- [ ] Then use the FatFs library to write CSV files that `tools/` can read directly
- [ ] Log a step response to the card with no laptop attached, then run `tools/analyze_step.py` on it
- [ ] Decode SPI on the logic analyzer, save a screenshot

**Done when:** a CSV from the SD card gives the same stats as a USB log of the same test.

### 5.5 FreeRTOS port

- [ ] Add FreeRTOS-Kernel (it has an RP2350 port) to the CMake build
- [ ] Tasks: control (highest priority, 1 kHz), serial commands, logging (USB/SD), display
- [ ] Pass data between tasks with queues; protect shared state properly
- [ ] Measure loop jitter on GP15, **bare-metal vs FreeRTOS**, and add both to the README results

**Done when:** the README has a bare-metal vs FreeRTOS jitter comparison from real captures.

### 5.6 Verilog quadrature decoder (chip-design style)

- [ ] Install Icarus Verilog and GTKWave (free)
- [ ] Write a quadrature decoder in Verilog (`hdl/`): input synchronisers, edge detection, up/down counter
- [ ] Self-checking testbench driven by **real A/B signals captured with the logic analyzer** (export from PulseView)
- [ ] Check the Verilog count matches the firmware's count for the same capture; waveform screenshot in `docs/img/`

**Done when:** the testbench passes on real captured encoder data.

### 5.7 KiCad PCB

- [ ] Draw the full schematic in KiCad (`hardware/`)
- [ ] 2-layer carrier board: Pico 2, TB6612 module, motor/encoder/battery connectors, OLED and SD headers
- [ ] Pass DRC, export Gerbers, put a 3D render in `docs/img/`
- [ ] Optional: get it made (costs extra and is outside the $50 budget; decide later)

**Done when:** the board passes DRC and the render is in the README.

Not planned: CAN bus. The Pico has no CAN controller and it needs a second node, so it's better as its own project.
