# Unit tests

These run the real firmware files on a computer, with no board. The folder
`stubs/` replaces the Pico SDK headers with small fakes.

| Test | What it checks |
|---|---|
| `test_logic.c` | every encoder transition, PID limits and anti-windup, bad and random commands |
| `test_encoder.c` | edges, reversing, noise and the count wrapping around |
| `test_control.c` | the control loop against a simple **simulated** motor (`plant.h`): speed, load, position, faults |
| `test_sd.c` | the SD card driver and LOG.CSV writer against a fake card |
| `test_pio.py` | runs `quadrature_encoder.pio` in a small emulator |
| `test_sd_log.py` | finding the end of a log on an SD card |
| `test_hil_suite.py` | the bench test script on the simulated board, including that it always stops the motor |

The simulated motor only checks the logic. Its numbers say nothing about the
real motor and never go in the README results.

```
cmake -S tests -B tests/build
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```

The build also makes `sim_board`, the whole program on the simulated motor. To
try the bench test without hardware (on Windows the file ends in `.exe`):

```
python tools/run_hil_suite.py --sim tests/build/sim_board
```
