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
- [ ] RPM vs duty-cycle sweep → plot; record max no-load RPM (README stat)
- [ ] Open-loop step response → plot with `tools/plot_step.py`

**Done when:** both plots (RPM vs duty sweep, open-loop step) exist in `docs/img/`.

## Phase 3: Control

- [ ] 1 kHz control tick with a repeating timer; toggle GP15 each tick
- [ ] Measure loop rate and jitter on the logic analyzer (README stat)
- [ ] Speed PID (`pid.c`) with output clamping and anti-windup
- [ ] Speed step response → `tools/analyze_step.py --kind speed`
- [ ] Compare P vs PI vs PID on the same step (one plot each, note gains)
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
- [ ] Link the repo from my portfolio: aidenzhang.vercel.app
