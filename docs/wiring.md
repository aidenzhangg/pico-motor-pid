# Wiring: Pico 2 ↔ TB6612FNG ↔ N20 encoder motor ↔ 4×AA

GPIO numbers (GPx) match the `#define`s in `firmware/motor.h`, `firmware/encoder.h`
and `firmware/control.h`. Physical pin numbers are for the Pico 2 / Pico 2 H
(pin 1 is top-left with the USB connector at the top).

## Block diagram

```
                 USB (power + serial)
                        │
                ┌───────┴────────┐
                │    Pico 2 H    │
                │                │ GP16 ─────────────► PWMA ┐
                │                │ GP17 ─────────────► AIN1 │
                │                │ GP18 ─────────────► AIN2 │  TB6612FNG
                │                │ GP19 ─────────────► STBY │   module
                │       3V3(OUT) ├────────────────────► VCC  │          AO1 ──► motor M1
                │            GND ├──────┬─────────────► GND  │          AO2 ──► motor M2
                │                │      │      ┌──────► VM   ┘
                │ GP20 ◄──────── enc A  │      │
                │ GP21 ◄──────── enc B  │      │   4×AA (≈6 V)
                │ 3V3 ─────────► enc VCC│      ├── (+)
                │ GND ─────────► enc GND│      │
                │ GP15 ─► logic analyzer│      └── (−) ──┐
                └────────────────┘      │                │
                                        └── COMMON GND ──┘
```

## Pin table

| Signal | Pico 2 GPIO | Pico 2 pin | Connects to | Notes |
|---|---|---|---|---|
| Motor PWM | GP16 | 21 | TB6612 `PWMA` | PWM slice 0 A, 20 kHz |
| Direction 1 | GP17 | 22 | TB6612 `AIN1` | |
| Direction 2 | GP18 | 24 | TB6612 `AIN2` | |
| Driver enable | GP19 | 25 | TB6612 `STBY` | low = standby (motor off) |
| Encoder A | GP20 | 26 | N20 encoder `A` / `C1` | |
| Encoder B | GP21 | 27 | N20 encoder `B` / `C2` | must be A + 1 for PIO |
| Loop timing probe | GP15 | 20 | logic analyzer channel | high while the control code runs: pulse width = execution time, rising-edge spacing = loop period |
| Logic supply | 3V3(OUT) | 36 | TB6612 `VCC`, encoder `VCC` | 3.3 V only |
| Ground | GND | 23 / 28 / 38 | TB6612 `GND`, encoder `GND`, battery (−), logic analyzer GND | **common ground** |
| Motor supply | — | — | battery (+) → TB6612 `VM` | **not** connected to the Pico |
| Motor | — | — | TB6612 `AO1`, `AO2` → motor `M1`, `M2` | swap to reverse direction |

### Phase 5 additions

| Signal | Pico 2 GPIO | Pico 2 pin | Connects to | Notes |
|---|---|---|---|---|
| UART0 TX | GP0 | 1 | logic analyzer (or a USB-UART adapter RX) | telemetry, 115200 baud |
| UART0 RX | GP1 | 2 | (USB-UART adapter TX, optional) | |
| I2C0 SDA | GP4 | 6 | OLED `SDA` | 400 kHz; the module has pull-ups |
| I2C0 SCL | GP5 | 7 | OLED `SCL` | |
| SPI1 SCK | GP10 | 14 | microSD `SCK` | |
| SPI1 MOSI (TX) | GP11 | 15 | microSD `MOSI` | |
| SPI1 MISO (RX) | GP12 | 16 | microSD `MISO` | |
| SPI1 CS | GP13 | 17 | microSD `CS` | driven as a GPIO |
| 3.3 V / GND | 3V3(OUT) 36 / GND | | OLED `VCC`/`GND`, microSD `VCC`/`GND` | check the SD module's VCC rating (3.3 V or 5 V) before powering it |

None of these pins clash with the motor, encoder or timing-probe pins above.

N20 encoder motors usually have a 6-wire connector (M1, M2, encoder VCC, GND, A, B),
but **wire colours vary between sellers**. Check the silkscreen on the encoder
board or the listing before powering anything.

## Safety notes

1. **Connect the grounds together.** Pico GND, TB6612 GND, battery (−), encoder GND
   and the logic analyzer ground must all be joined. Without a common ground the
   PWM and direction signals have no reference and the driver behaves randomly.
2. **Keep motor power separate from the Pico's 3.3 V.** The 4×AA pack goes **only**
   to `VM` on the TB6612FNG. The Pico's 3V3(OUT) only powers logic (TB6612 `VCC`
   and the encoder). Never connect battery (+) to 3V3, VSYS or VBUS.
3. **Never back-power the Pico from the motor supply.** The Pico is powered from
   USB only. Motor current spikes and back-EMF on the battery rail can reset or
   damage it.
4. Power the encoder from **3.3 V**, not the battery, so its A/B outputs stay at
   3.3 V logic levels for the Pico GPIOs.
5. Fresh alkaline AAs give up to about 6.4 V, within the TB6612's 4.5–13.5 V `VM`
   range and close to the N20's 6 V rating. Don't stall the motor at full duty for long.
6. Optional, if you have them on hand (not in the BOM): a 47–100 µF electrolytic
   across `VM`–`GND` near the driver, and a 0.1 µF ceramic across the motor terminals,
   reduce noise on the encoder lines.
7. Wire everything with power **off**. Check with the multimeter: no short between
   `VM` and `GND`, and between 3V3 and `GND`, before plugging in USB or the batteries.

## Bring-up order

1. Pico only on USB: blink + serial heartbeat.
2. Probe GP16 on the logic analyzer: check the PWM frequency and duty.
3. Add the TB6612 with `VCC` from 3V3 and **no** battery: check AIN1/AIN2/STBY levels.
4. Connect the battery to `VM` and the motor: open-loop duty commands.
5. Connect the encoder: check A/B on the logic analyzer while turning the shaft by hand.
