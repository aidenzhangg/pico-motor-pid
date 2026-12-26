# Plan

Tick boxes as you go and write notes in [BUILD_LOG.md](BUILD_LOG.md).

*(code written)* means the code exists, builds and passes its tests on a computer,
but hasn't been checked on the real board yet. Tick the box once it has.

**The question version one answers:** *how much does the motor's speed drop
under a load, and how quickly does my controller bring it back?*

Phases 1–4 are **version one**: speed control, a repeatable load test, one
measured embedded trade-off, and a timing proof. Phase 5 adds position control
and the extensions (tests, PIO, UART, I2C, SPI, FreeRTOS, Verilog, KiCad).

## Phase 1: Bring-up

- [x] Install the Pico SDK toolchain; build and flash the blink + serial heartbeat
- [x] See the heartbeat in a serial terminal over USB
- [x] Write the PWM driver (`motor.c`): pick TOP and the clock divider for 20 kHz
- [x] Check PWM frequency and duty cycle on the logic analyzer (save a screenshot to `docs/img/`)
- [x] Wire the TB6612FNG (logic first, then motor power), following `docs/wiring.md`
- [ ] Open-loop motor: forward, reverse, brake, coast
- [x] Serial command parser (`serial_cmd.c`): `duty`, `stop`, `help`

**Done when:** a serial command (`duty 0.5`) sets the motor speed.

## Phase 2: Sensing and the speed-estimator trade-off

- [ ] Look at encoder A/B on the logic analyzer while turning the shaft by hand
- [ ] *(code written)* Encoder decoding with GPIO interrupts (`encoder.c`, `ENCODER_USE_PIO 0`)
- [x] Measure counts per output-shaft revolution (README stat): 18732 counts over 13 turns = 1441
- [ ] *(code written)* CSV logging (`log on`/`log off`) + `tools/log_serial.py`
- [ ] Add every logged run to the SQLite database (`tools/runs_db.py add`), with notes (battery voltage, load)
- [ ] RPM vs duty-cycle sweep → plot; record max no-load RPM (README stat)
- [ ] Find the **open-loop duty** that gives your target speed with no load (e.g. 120 RPM). Write it down: it's the baseline for the load test
- [ ] *(code written)* **Embedded trade-off: speed estimation.** Add a raw log mode that prints `time_us,count` every tick. Record a few seconds at low RPM, then a duty step
- [ ] Run `tools/compare_speed_estimators.py` on that one trace: 1 ms window vs longer windows. How much does the estimate jump at low RPM? How much later does a longer window see the speed change?
- [ ] **Choose the window for the controller from that data**, and write the reasoning in `BUILD_LOG.md` (this is the design-decision paragraph for the README)

**Done when:** the RPM-vs-duty plot and the speed-estimator plot are in `docs/img/`, and you've chosen an estimator with numbers to back it.

## Phase 3: Speed control and the load test

- [ ] *(code written)* 1 kHz control tick with a repeating timer
- [ ] *(code written)* **Timing proof:** drive GP15 **high when the control callback starts and low when it ends**. On the logic analyzer: pulse width = execution time, rising-edge spacing = loop period
- [ ] Capture timing with **logging off and logging on**; record period, jitter and execution time for both (README stats; save the captures)
- [ ] *(code written)* Speed control with **P, then PI** (`pid.c` with output clamping and anti-windup)
- [ ] Run the automated bench test: `tools/run_hil_suite.py`
- [ ] Speed step response → `tools/analyze_step.py --kind speed`
- [ ] Add the **D term only if you can name the problem it solves** (e.g. overshoot you measured). If PI is good enough, say so and why
- [ ] Build the **load rig**: a small spool on the shaft lifting a known mass (see BOM.md). Keep the spool, mass and starting position the same every time; choose a mass the motor lifts comfortably
- [ ] **Load test, open loop:** run at the baseline duty from Phase 2, apply the load, log it
- [ ] **Load test, PI:** same target speed, same load, log it
- [ ] `tools/analyze_load.py --open ... --pi ...` → speed drop, dip, recovery time, and one plot with both runs (README stats)

**Done when:** one plot shows open loop vs PI under the same load, with the raw CSVs in `data/`.

## Phase 4: Version one release

- [ ] Short video of the load test (open loop, then PI), linked at the top of the README
- [ ] The open-loop-vs-PI plot and the raw CSVs in `data/`
- [ ] One timing capture (logic analyzer screenshot) in `docs/img/`
- [ ] A paragraph in the README on **a design decision you changed after seeing the data** (e.g. the speed-estimator window)
- [ ] All version-one README stats filled from real data (no measurable TBDs left)
- [ ] Wiring photo or diagram in `docs/`
- [ ] "What I learned" section written
- [ ] Link the repo from my portfolio site

**Done when:** someone who has never tuned a motor can watch the video and see why feedback matters.

## Phase 5: Position control and extensions (after version one)

Start with 5.1 and 5.2. After that, the order is up to you.

### 5.1 Position control (second release)

- [ ] *(code written)* Counts → degrees; position loop on top of (or instead of) the speed loop
- [ ] 90° step and hold → `tools/analyze_step.py --kind position`
- [ ] Push the shaft away and watch it return; log it

**Done when:** `pos 90` holds 90° with real numbers in the README.

### 5.2 Host-side unit tests + CI (do this first among the extensions)

- [x] Unit tests compiled with gcc on the laptop for: **encoder transitions** (valid +1/−1 steps and illegal jumps), **output saturation**, and **anti-windup**. Keep that logic in plain functions with no hardware calls so it can be tested
- [x] GitHub Actions workflow on Ubuntu: build the firmware with the Pico SDK, run the unit tests, run the bench-test tool on the simulated board
- [x] CI status badge at the top of the README

**Done when:** every push builds the firmware and runs the tests automatically.

### 5.3 PIO encoder decoding (embedded firmware direction)

- [ ] *(code written)* Encoder decoding with PIO (`quadrature_encoder.pio`, `ENCODER_USE_PIO 1`)
- [ ] Compare IRQ vs PIO at max speed (error count, CPU time per tick on GP15)

**Done when:** a table compares IRQ and PIO with measured numbers.

### 5.4 UART

- [ ] *(code written)* Hardware UART0 on GP0 (TX) / GP1 (RX) at 115200 baud, streaming the same CSV telemetry as USB
- [ ] Decode the bytes with the logic analyzer (PulseView UART decoder) and save a screenshot

**Done when:** the logic analyzer decodes the same lines you see over USB.

### 5.5 I2C: OLED status display

- [ ] SSD1306 0.96" OLED on I2C0: GP4 (SDA), GP5 (SCL), 400 kHz
- [ ] *(code written)* Write the driver yourself from the SSD1306 datasheet: init sequence, framebuffer, simple text
- [ ] *(code written)* Show mode, setpoint, measured value and gains, updated about 10 times a second
- [ ] Decode I2C on the logic analyzer (address, ACKs), save a screenshot
- [ ] Re-measure control-loop timing: the display must not disturb the 1 kHz loop

**Done when:** the display updates live and loop timing is unchanged (with numbers).

### 5.6 SPI: microSD data logging

- [ ] microSD module on SPI1: GP10 (SCK), GP11 (MOSI), GP12 (MISO), GP13 (CS)
- [ ] *(code written)* Raw SPI first: initialise the card (CMD0, CMD8, ACMD41) and read one block, from the SD spec
- [ ] *(code written)* Write a CSV file that `tools/` can read: `sd_log.c` overwrites a ready-made `LOG.CSV` on a FAT32 card (made and read with `tools/sd_log.py`), instead of using the FatFs library
- [ ] Run the load test with no laptop attached, logging to the card, then analyse it with `tools/analyze_load.py`
- [ ] Decode SPI on the logic analyzer, save a screenshot

**Done when:** a CSV from the SD card gives the same stats as a USB log of the same test.

### 5.7 FreeRTOS port

- [ ] *(code written)* Add FreeRTOS-Kernel (it has an RP2350 port) to the CMake build
- [ ] *(code written)* Tasks: control (highest priority, 1 kHz), serial commands, logging (USB/SD), display
- [ ] *(code written)* Pass data between tasks with queues; protect shared state properly
- [ ] Measure loop timing on GP15, **bare-metal vs FreeRTOS**, and add both to the README results

**Done when:** the README has a bare-metal vs FreeRTOS timing comparison from real captures.

### 5.8 Verilog quadrature decoder (digital hardware direction)

- [ ] Install Icarus Verilog and GTKWave (free)
- [ ] *(code written)* Write a quadrature decoder in Verilog (`hdl/`): input synchronisers, edge detection, up/down counter
- [ ] **Self-checking** testbench (written, with generated signals), then driven by **real A/B signals captured with the logic analyzer** (export from PulseView)
- [ ] Check the Verilog count matches the firmware's count for the same capture; waveform screenshot in `docs/img/`

**Done when:** the testbench passes on real captured encoder data.

### 5.9 KiCad PCB (board design direction)

- [ ] Draw the full schematic in KiCad (`hardware/`)
- [ ] 2-layer carrier board: Pico 2, TB6612 module, motor/encoder/battery connectors, OLED and SD headers
- [ ] Pass DRC, export Gerbers, put a 3D render in `docs/img/`
- [ ] Optional: have it made, assemble it and test it (costs extra and is outside the $50 budget; decide later)

**Done when:** the board passes DRC and the render is in the README (or it's built and tested).

Not planned: CAN bus. The Pico has no CAN controller and it needs a second node, so it's better as its own project.
