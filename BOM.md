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
| **Project total (estimate)** | | **≈ $44** | | under the $50 budget |

## Reusable tools and spares (not counted in the project total)

Shared with future projects.

| Item | Qty | Approx. CAD (estimate) | Source | Notes |
|---|---|---|---|---|
| 24 MHz 8-ch USB logic analyzer | 1 | $12 | AliExpress | works with PulseView / sigrok (fx2lafw) |
| Spare N20 encoder motor | 1 | $13 | AliExpress | backup in case one gets burnt out |

## What each part does

| Part | Purpose in this project |
|---|---|
| Raspberry Pi Pico 2 H | The brain. Runs the firmware: generates PWM, decodes the encoder (IRQs, then PIO), runs the 1 kHz PID loop, and talks to the laptop over USB serial. "H" = pre-soldered headers, so it plugs straight into the breadboard. |
| N20 6V gear motor + Hall encoder | The thing being controlled (the "plant"). The encoder is what makes it **closed-loop**: its A/B pulses tell the Pico how far and how fast the shaft turned. Without it there is nothing to feed back. The gearbox gives torque and fine position resolution. |
| TB6612FNG driver | A Pico pin gives a few mA at 3.3 V; the motor needs hundreds of mA at ~6 V and must run both ways. This H-bridge switches battery power to the motor according to the Pico's PWM (speed) and AIN1/AIN2 (direction, brake). Chosen over the old L298N because it uses MOSFETs (≈0.5 V drop instead of ≈2 V) and accepts 3.3 V logic. |
| 4×AA battery pack | Separate ≈6 V supply for the motor only. Keeps motor current spikes and electrical noise off the Pico's USB/3.3 V power, so the Pico doesn't reset or misread the encoder. |
| Breadboard + jumper wires | Solderless wiring, so you can rewire and debug quickly. |
| USB logic analyzer (tool) | Lets you *see* digital signals: check PWM frequency and duty, A/B encoder phase, and measure control-loop rate and jitter (a README stat). Its screenshots are evidence in the final write-up. |
| Spare N20 motor (spare) | Stalling a motor during PID tuning can burn it out or strip the gears. A spare keeps the project moving. |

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

Picked for cheapest price from a seller that's reliable for Canada. Prices are from
search snapshots and change often: **check the page before buying.**

| Part | Buy here | Listed price | Why this one |
|---|---|---|---|
| Pico 2 H | [PiShop.ca: Raspberry Pi Pico 2 with Header](https://www.pishop.ca/product/raspberry-pi-pico-2-with-header/) | ≈ $8.95 CAD | Official Raspberry Pi reseller in Canada, genuine board, ships domestically |
| N20 6V encoder motor | [AliExpress: GA12-N20 6V, Hall encoder (7 PPR)](https://www.aliexpress.com/item/3256807284283899.html) | ≈ US$5 (shown in CAD at checkout) | Cheapest listing with a 6 V option and Hall quadrature encoder. Pick a **~200–300 RPM** variant: slow enough to control, fast enough to show a step response |
| TB6612FNG module | [Amazon.ca: POCREATION TB6612FNG, 2-pack](https://www.amazon.ca/POCREATION-TB6612FNG-Stepper-Driver-Controller/dp/B09MN94LVF) | ≈ $12.58 CAD for 2 | Fast and easy returns, and the second board is a spare. Cheapest option: [AliExpress search](https://www.aliexpress.com/w/wholesale-tb6612fng-module.html) (≈ $2–4, slow shipping) |
| 4×AA holder + batteries | [AliExpress search: 4×AA holder with switch](https://www.aliexpress.com/w/wholesale-4-aa-battery-holder-switch.html) + alkaline AAs from Dollarama/Walmart | ≈ $1–3 + ≈ $5 | Not a specific listing yet; a holder with an on/off switch is handy for cutting motor power fast |
| Breadboard + jumper kit | [Amazon.ca search: 830-point breadboard + jumper wires](https://www.amazon.ca/s?k=830+point+breadboard+jumper+wires) | ≈ $9–15 CAD | Not a specific listing yet; get a full-size 830-point board and male-male + male-female jumpers |
| Logic analyzer (tool) | [Amazon.ca: 24 MHz 8-ch USB logic analyzer](https://www.amazon.ca/Channel-Analyzer-Billion-Samples-Buffering/dp/B0BVWRH57W) | ≈ $13.41 CAD | Cheapest Canadian listing; works with PulseView (sigrok, fx2lafw driver) |
| Spare N20 motor (spare) | Same AliExpress listing as above, order 2 | ≈ US$5 | Same motor means same encoder resolution |

Alternatives seen: [BC Robotics Pico 2H starter kit](https://bc-robotics.com/shop/raspberry-pi-pico-starter-kit/)
(≈ $26.95 CAD, includes breadboard and USB cable, but costs more than buying the parts separately);
[Canada Robotix SparkFun TB6612FNG](https://www.canadarobotix.com/products/2369) (≈ $15, genuine SparkFun board).

## Free access (no cost)

Soldering station, multimeter and oscilloscope at the **Sedra Student Design Centre (E5)**
or the **WARG** bay.
