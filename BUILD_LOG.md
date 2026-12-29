# Build log

Short, dated notes. Newest entry at the top. Copy the template for each session.
Capture what you measured (serial output, logic-analyzer screenshots, multimeter
readings), not just what you think happened.

---

## Entries (newest first)

### 2026-12-29: Loop timing on the logic analyzer

**Phase:** 3

**What I tried:**
- Logic analyzer on GP15 (pin 20) and GND (pin 18), recorded in PulseView.
- PI controller running at almost zero power (Ki set to 0, target 1 RPM), so the motor did not turn. Once with logging off, once with it on.

**What I measured** (`data/20261229_gp15_pi_log_off.sr`, `data/20261229_gp15_pi_log_on.sr`):
- Period 1000.05 us. It varied by no more than about two samples (off) or one (on).
- Execution time 1.65 us with logging off, about 12 us with logging on.

**What broke:**
- PulseView kept showing an old recording after the analyzer was replugged. Connect to Device fixed it.
- With logging on, 24 MHz was too fast and the recording stopped early, so I used 8 MHz.
- The first 33 ms of that recording has jumps of exactly 2048 samples. That is the analyzer losing blocks, not the Pico, so the script skips the first 50 ms.

**Next:** repeat it with the motor spinning, and finish the load test.

### 2026-12-28: First load test lift, fixed power

**Phase:** 3

**What I tried:**
- Paper roll (about 24 mm) on the shaft at the desk edge, thread, and a bag of 5 Canadian quarters on the floor: about 22 g at 4.4 g each (listed coin weight, not weighed), not counting the thread and bag.
- Fixed duty 0.385, 8 turns. The bag lifted from the floor nearly to the top.

**What I measured** (`data/20261228_175802_load_open_duty0.385.csv`, run 28):
- About 121 RPM for a moment before the thread went tight, then a jerk, then 97.5 RPM on average while lifting. About 20% slower, and it did not recover.
- Only about 0.2 s at full speed before the load, so the starting speed is rough. Not used for the README yet.

**What broke:**
- Thin motor and encoder wires kept slipping out of the breadboard. The encoder's green light shows when its power is lost.
- The thread slid off the roll in several other tries.

**Next:** the same lift with PI control, from the same starting spot, then repeat both.

---

## Template

### YYYY-MM-DD: <one-line title>

**Phase:** 1 / 2 / 3 / 4

**What I tried:**
-

**What broke:**
-

**How I fixed it:**
-

**Measurements / evidence:** (link files in `data/` or `docs/img/`)
-

**Next:**
-

---

<!-- Entries go below this line -->
