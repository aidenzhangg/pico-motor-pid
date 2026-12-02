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
