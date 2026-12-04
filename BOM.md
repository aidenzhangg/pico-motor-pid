# Bill of materials

All prices are **estimates** in CAD (approximate, December 2026, mostly AliExpress),
not receipts. Update them with what you actually paid. Machine-readable copy: [BOM.csv](BOM.csv).

## Project parts (budget: under $50 CAD)

| Part | Qty | Approx. CAD (estimate) | Source | Notes |
|---|---|---|---|---|
| Raspberry Pi Pico 2 H (pre-soldered headers) | 1 | $11 | AliExpress | RP2350; "H" = headers already soldered |
| N20 6V gear motor with Hall quadrature encoder | 1 | $13 | AliExpress | check gear ratio and encoder PPR in the listing |
| TB6612FNG dual motor driver module | 1 | $4 | AliExpress | only channel A used |
| 4×AA battery holder + batteries | 1 | $7 | AliExpress / local | motor supply (≈6 V), separate from the Pico |
| Breadboard + jumper wire kit | 1 | $9 | AliExpress | |
| 0.96" SSD1306 OLED display, I2C (Phase 5) | 1 | $2 | AliExpress | live status screen; I2C practice |
| microSD card module, SPI, pins soldered (Phase 5) | 1 | $2 | AliExpress | data logging to SD; SPI practice |
| Load rig: spool, thread, known mass | 1 | $0 | household | see "Load rig" below |
| **Project total (estimate)** | | **≈ $48** | | ≈ $44 for version one (Phases 1–4); the OLED and microSD module are Phase 5 parts |

## Reusable tools and spares (not counted in the project total)

Shared with future projects.

| Item | Qty | Approx. CAD (estimate) | Source | Notes |
|---|---|---|---|---|
| 24 MHz 8-ch USB logic analyzer | 1 | $10 | AliExpress | Type-C version; works with PulseView / sigrok (fx2lafw) |
| Spare N20 encoder motor | 1 | $13 | AliExpress | backup in case one gets burnt out |

## Why you need each part

### Raspberry Pi Pico 2 H: the brain
- **Job:** runs your firmware. It makes the PWM signal, reads the encoder, runs the PID loop 1000 times a second, and talks to your laptop over USB.
- **Without it:** nothing decides how hard to drive the motor.
- **Why the "H":** the pins come attached, so it pushes straight into the breadboard with no soldering.

### N20 6V gear motor + Hall encoder: what you're controlling
- **Job:** the motor is the thing being controlled. The encoder on its back sends pulses (A and B) as the shaft turns, so the Pico knows the exact position and speed.
- **Without the encoder:** the Pico would just be guessing. Feedback from the encoder is what makes this a *closed-loop* controller, which is the whole point of the project.
- **Why the gearbox:** it slows the shaft down and multiplies torque and encoder counts per turn, so you get fine position control.

### TB6612FNG driver: the muscle
- **Job:** a Pico pin can only supply a few milliamps at 3.3 V. The motor needs hundreds of milliamps at about 6 V and has to spin both ways. The driver is a set of electronic switches (an H-bridge) that connects the battery to the motor whenever the Pico tells it to.
- **Without it:** connecting the motor straight to a Pico pin won't turn it, and the current spikes and voltage kicks from the motor can kill the pin.
- **Why this chip:** it accepts 3.3 V signals from the Pico and wastes much less power than the older L298N.

### 4×AA battery pack: motor power
- **Job:** gives the motor its own ≈6 V supply.
- **Without it:** running the motor from the Pico's USB power causes voltage dips and electrical noise that can reset the Pico or corrupt encoder readings. A separate supply keeps the "brain" power clean.
- **Why a switch:** you can cut motor power instantly if something goes wrong.

### Breadboard: where everything connects
- **Job:** a plastic board full of spring clips connected in rows. Push a pin into a hole and it connects to every other hole in that row. The Pico, the driver and all the wires plug into it.
- **Without it:** you'd have to solder every connection permanently, so every wiring mistake would mean desoldering.
- **Why full-size (830 points):** room for both the Pico and the driver, plus the long power rails down the sides for ground, 3.3 V and battery power.

### Jumper wires: the connections
- **Job:** short wires with pins on the ends that link the parts together on the breadboard: Pico to driver, driver to motor, encoder to Pico, all the grounds together.
- **Male-male:** for breadboard hole to breadboard hole.
- **Male-female:** for plugging onto pins that stick out, like the motor's encoder cable or logic-analyzer clips, and into the breadboard.
- **Without them:** there's no way to wire the parts together.

### USB logic analyzer: your eyes (reusable tool)
- **Job:** records digital signals from up to 8 wires at once and shows them as waveforms on your laptop.
- **Uses in this project:** check that your PWM frequency and duty cycle are correct, see the encoder's A/B pulses, and measure your control loop's real timing and jitter (a README stat).
- **Without it:** when something doesn't work you can't see what the signals are actually doing. You'd be guessing. Its screenshots are also proof in your write-up.

### 0.96" OLED display (I2C, Phase 5): live status screen
- **Job:** a small screen that shows mode, setpoint, measured speed or angle, and gains, so the robot explains itself in the demo video.
- **Skill:** I2C, one of the most common protocols in embedded job postings. You write the SSD1306 driver yourself from its datasheet.
- **Without it:** the project works fine. This is an extension for skills and demo quality.

### microSD card module (SPI, Phase 5): data logging
- **Job:** writes step-response CSVs straight to a microSD card, so you can run tests without a laptop attached and analyze them later with `tools/`.
- **Skill:** SPI, the other must-know embedded protocol, plus working with a filesystem (FatFs).
- **Needs:** any microSD card (an old one is fine, 1–32 GB, formatted FAT32). Not counted in the budget if you already have one.

### Load rig (free, household items): the repeatable load
- **Job:** gives the load test the same load every time, so open loop and PI can be compared fairly.
- **Spool:** wrap a few layers of tape around the motor shaft (or press a bottle cap or small pulley onto it) to make a small drum. Note its radius.
- **Thread + mass:** tie thread to the spool and hang a known mass: e.g. coins in a small bag (a Canadian quarter is 4.4 g, a loonie 6.27 g). Start around 20–50 g and pick a mass the motor lifts comfortably.
- **Mount:** tape the motor firmly to the edge of a table so the mass hangs straight down. Start each test from the same thread length.
- **Keep it the same:** same spool, same mass, same starting position for every run. Write them in `BUILD_LOG.md`.

### Spare N20 motor
- **Job:** a backup.
- **Why:** while tuning the PID, a motor can stall at full power for a while. That can burn it out or strip its tiny plastic or metal gears. With a spare, you don't wait weeks for a new one to ship.

## Choosing the GA12-N20 variant: get **6 V, ~300 RPM**

The listing sells the same motor with different gearboxes. The RPM option is just
the gear ratio: lower RPM = higher ratio = more torque and more encoder counts per
output revolution.

- **Encoder maths.** The 7 PPR Hall encoder sits on the *motor* shaft, before the
  gearbox. In 4× decoding that's 28 counts per motor rev, so
  counts per output rev ≈ 28 × gear ratio. A ~300 RPM variant (often ≈1:50–1:100,
  check the listing) gives ≈1400–2800 counts/rev, i.e. ≈0.13–0.26° per count.
  That's plenty for a clean 90° position step.
- **Encoder speed is about the same for every variant.** The motor shaft spins at
  roughly the same speed whatever the gearbox, so the edges per second the Pico must
  handle are similar for all options. Gearing only changes resolution, torque and
  output speed.
- **Why not slower (15–100 RPM)?** Steps take ages, the demo looks sluggish, and
  speed control is less interesting.
- **Why not faster (500–1500 RPM)?** Low gear ratio → coarse position (a 1:10 gives
  ≈280 counts/rev, ≈1.3° per count), little torque, and it's hard to hold for the
  disturbance test.
- **Check before ordering:** the variant is rated at **6 V** (some sellers quote
  12 V speeds), the encoder is listed as Hall/quadrature with A and B outputs, and
  the gear ratio is stated. On 4×AA under load expect somewhat less than the rated
  RPM. Record the real ratio in BUILD_LOG.md: you'll measure counts/rev anyway.

## Where to buy (links checked 2026-12-02)

**No soldering needed:** every pick below is a pre-soldered or plug-in version.
Prices are from search snapshots and change often, so **check the page before buying.**

| Part | Buy here | Listed price | Solder? | What to check / why |
|---|---|---|---|---|
| Pico 2 H | [AliExpress search: Raspberry Pi Pico 2H](https://www.aliexpress.com/w/wholesale-raspberry-pi-pico-2h.html) | ≈ US$11 | No | Put it in the **same AliExpress order as the motor** so shipping is combined. Pick the variant named **Pico 2H** (or "Pico 2 with header"): RP2350, headers soldered. **Not** "Pico H" (old RP2040) and **not** "2W"/"2WH" (wireless: different LED wiring, the firmware is set up for `pico2`). Choose a seller with a high rating and many orders. |
| N20 6V encoder motor | [AliExpress: GA12-N20 6V, 7 PPR Hall encoder (Wanshun Motor Store)](https://www.aliexpress.com/item/1005007571722097.html) | ≈ C$1.74 deal (C$10.68 normally), free shipping | No | Choose **Speed: 300 RPM** and **6V**. 4.8 stars, 95 reviews, 2,000+ sold. Comes with a 6-wire cable: a white plug on the encoder end and bare tinned ends on the other, which push into the breadboard. |
| TB6612FNG module | [AliExpress: TB6612 Dual Motor Driver (FAR EAST ELECTRONICS)](https://www.aliexpress.com/item/1005005756666126.html) | ≈ C$1.74 new-shopper deal (C$2.39 normally) | No | Choose **Color: TB6612FNG weld** ("weld" = pins soldered on) and **Model: 1PCS**. **Not** "solderless" (that one comes with loose pins) and **not** DRV8833 (a different chip). 4.8 stars, 3,000+ sold. Add it to the same AliExpress cart. |
| 4×AA holder + batteries | [AliExpress search: 4×AA holder with switch](https://www.aliexpress.com/w/wholesale-4-aa-battery-holder-switch.html) + alkaline AAs from Dollarama/Walmart | ≈ $1–3 + ≈ $5 | No | Pick one with an on/off switch. Twist each lead tightly around a male jumper pin and tape it to plug into the breadboard. |
| Breadboard + jumper kit | [Amazon.ca: 830-point breadboard + 65 male-male jumper wires (B01FJ7FJKO)](https://www.amazon.ca/dp/B01FJ7FJKO) | ≈ $10.99 CAD | No | One full-size 830-point board plus 65 flexible male-male jumpers, enough for this build. 4.4 stars. Free shipping with Prime. (AliExpress breadboards were more expensive once the new-shopper deal was used up.) |
| Logic analyzer (tool) | [AliExpress: USB Logic Analyzer 24 MHz 8CH (REALPOW)](https://www.aliexpress.com/item/1005009034125319.html) | ≈ C$9.16 (C$10.37 normally) | No | Choose **Color: Type-C USB** (works with any USB-C cable). 4.8 stars, 91 reviews, 2,000+ sold. Comes with 10 colour leads. Works with PulseView (sigrok, fx2lafw driver). Check the total includes free shipping. Faster alternative, same hardware: [Amazon.ca HiLetgo B077LSG5P2](https://www.amazon.ca/dp/B077LSG5P2), ≈ $24.85, arrives in a few days with Prime. |
| OLED display, I2C (Phase 5) | [AliExpress: 0.96" OLED IIC SSD1306 128×64](https://www.aliexpress.com/item/1005006141235306.html) | ≈ C$1.74 new-shopper deal (C$3.98 normally) | No | Choose **White 1pcs** (or Blue / Yellow Blue, all work). Must be the **4-pin I2C** version (GND, VCC, SCL, SDA). 4.8 stars, 1,598 reviews, 10,000+ sold. |
| microSD module, SPI (Phase 5) | [AliExpress: Micro SD card module, welded pins, SPI](https://www.aliexpress.com/item/1005007791835667.html) | ≈ C$1.74 new-shopper deal (C$9.71 normally) | No | Choose **Color: Mini Card Welding** and **1PCS** ("welding" = pins soldered on). Choice item, free shipping. 4.9 stars, 492 reviews. If the deal price doesn't apply at checkout, skip it for now: it's a Phase 5 part. |
