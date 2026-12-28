# Build log

Short, dated notes. Newest entry at the top. Copy the template for each session.
Capture what you measured (serial output, logic-analyzer screenshots, multimeter
readings), not just what you think happened.

---

## Entries (newest first)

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
