# Wiring

Defaults match the simple firmware draft. Change pins in one place
(the `PIN_` defines) if your board layout differs.

> Design + simulation only: not built, not tested on hardware, and no
> hardware test is planned. This is the intended wiring, not a verified
> one.

## Pin map (ESP32)

| Function | GPIO | Notes |
| --- | --- | --- |
| X stepper STEP | 26 | To TMC2209 STEP |
| X stepper DIR | 27 | To TMC2209 DIR |
| Y stepper STEP | 14 | To TMC2209 STEP |
| Y stepper DIR | 12 | To TMC2209 DIR |
| Drivers ENABLE (shared) | 13 | Active LOW on TMC2209 |
| X endstop | 34 | Input-only pin, external pull-up, switch to GND |
| Y endstop | 35 | Input-only pin, external pull-up, switch to GND |
| Qi module enable | 25 | Via MOSFET/transistor switching module power, or module EN pin if it has one |
| Qi receiver-detect input | 33 | From module status pin; level-shift if module is 5 V logic |
| NTC thermistor | 32 | ADC1 pin; divider: 3.3 V — 10 kΩ — node — NTC — GND |
| Status LED | 2 | Onboard LED on most devkits |
| Trigger button | 0 | BOOT button works as manual trigger |
| Camera | — | Separate unit above the desk; sends phone-centre coordinates (serial/UART or network), no image. In the simple draft, coordinates arrive as the `centre X Y` serial command |

## Power tree

```
12 V PSU ──┬── TMC2209 VMOT (both drivers)      [bulk cap 100 µF at each]
           ├── Buck 12→9/5 V ── Qi module input [switched by MOSFET from GPIO25]
           └── Buck/LDO 12→5 V ── ESP32 VIN (or power ESP32 from USB while debugging)
Common ground everywhere. Star-ground the motor supply return.
```

Rules that save boards:

- **Never** connect/disconnect stepper motors while drivers are powered.
- Set TMC2209 current (Vref or UART) to ~70 % of motor rating; the gantry
  is light, torque is not the bottleneck, heat and noise are.
- The Qi module's detection pin: its voltage and logic sense are
  module-dependent and unverified here. If it swings 0–5 V, divide it down
  before GPIO33; set `QI_DETECT_ACTIVE_HIGH` in firmware to match the
  module's datasheet.
- Endstops on GPIO34/35 have **no internal pull-ups** — fit external 10 kΩ
  pull-ups to 3.3 V, switch contacts to GND, firmware reads LOW = triggered.

## Camera link

The camera is not wired to the ESP32's GPIO. It sits above the desk,
processes frames locally, and sends only the phone centre in desk-plane
(OXY) millimetre coordinates plus a confidence. The firmware rejects
stale, low-confidence, or out-of-travel fixes and falls back to sensor
search. No image crosses this link and nothing is stored.
