# Wiring

Defaults match `firmware/airdesk/airdesk.ino`. Change pins in one place
(the `PIN_` defines) if your board layout differs.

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
| Trigger button | 0 | BOOT button works for v1 manual trigger |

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
- The Qi module's detection pin: measure its voltage with a multimeter
  during the bench test (phone on coil vs off). If it swings 0–5 V, divide
  it down before GPIO33. If it's an LED pin, tap it through a resistor and
  confirm the logic sense, then set `QI_DETECT_ACTIVE_HIGH` in firmware.
- Endstops on GPIO34/35 have **no internal pull-ups** — fit external 10 kΩ
  pull-ups to 3.3 V, switch contacts to GND, firmware reads LOW = triggered.

## Bench test before building mechanics

1. Power the Qi module alone. Charge your phone on it. Confirm it works
   through your chosen desktop panel material/thickness.
2. Find the detection signal. Watch it change phone-on vs phone-off.
3. Wire ESP32 + one driver + one motor on the bench; run firmware serial
   commands `home`, `move 100 0`, `qi on`, `status` and verify each.
4. Only then build the gantry.
