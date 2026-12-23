# Bill of materials

Prices are rough ranges (AliExpress-class sourcing) — check locally; nothing
here is a quote. This is a design document: nothing has been bought, built,
or tested, and no hardware test is planned.

## Small design (400 × 300 mm charging area)

| Part | Qty | Notes | Rough cost |
| --- | --- | --- | --- |
| ESP32 dev board (ESP32-WROOM-32) | 1 | Any common devkit | $5–9 |
| Qi transmitter module, 10–15 W, with receiver-detection/status output | 1 | **Must expose a detection signal** (status LED pin or FOD pin). Coil + driver board type | $6–14 |
| NEMA 17 stepper motors | 2 | 1.5–1.8 A, 40 mm body | $9–14 ea |
| TMC2209 stepper drivers | 2 | Quiet StealthChop; A4988 works but is loud | $4–7 ea |
| 12 V power supply, ≥ 3 A | 1 | Motors + buck to 5/9 V for Qi module | $8–15 |
| Buck converter (12 V → 9 V or 5 V, ≥ 2 A) | 1 | Match your Qi module input | $2–5 |
| MGN12 linear rails, 400 mm + carriages | 2–3 | Or 8 mm rods + LM8UU (cheaper) | $10–20 |
| GT2 belt + 20T pulleys + idlers | 1 set | Or T8 lead screws | $6–12 |
| Microswitch / optical endstops | 2 | X and Y homing | $1–3 |
| NTC thermistor 10 kΩ + 10 kΩ resistor | 1 | Coil temperature | $1 |
| 2020 aluminium extrusion + brackets | ~2 m | Frame | $10–18 |
| Acrylic sheet 3–5 mm, 450×350 mm | 1 | Desktop panel | $6–12 |
| Cable chain 10×15 mm | 1 m | X-axis cable management | $4–8 |
| Wire, connectors, screws, heat-shrink | — | The usual drawer tax | $5–10 |
| USB-C Qi receiver pad (only if your phone has no built-in Qi) | 1 | Thin pad that plugs into USB-C and hides inside the phone case; many budget phones (e.g. TECNO SPARK 30 5G) are wired-only and need this or the desk has nothing to charge. 5–10 W class, slower than wired | $3–8 |
| USB camera above the desk | 1 | Sees the phone; frames go to the PC only, never stored or uploaded | $6–15 |
| Weak PC as processing unit (old desktop/mini-PC, 8 GB RAM is plenty) | 1 | The desk's brain/server: runs the detector, computes OXY centre coordinates, commands the ESP32 over serial. Reuse an old PC — $0 if you already have one; tens of watts, i.e. the desk's biggest electrical load (Qi delivers only ~5–15 W) | $0–60 used |
| Camera mount (arm / shelf / ceiling) | 1 | Must see the whole charging area | $3–10 |
| Optional: MPR121 capacitive touch board | 1 | Fallback phone-placement detection when the camera has no fix | $3–6 |
| Optional: 40 mm 12 V fan | 1 | Cavity ventilation | $3–6 |

**Small-design total: roughly $100–195 if you reuse a PC you already
own** (the $0 end of the PC row), depending on rails, camera and
sourcing. **Buying the used PC adds up to $60, pushing the upper end
to roughly $255.**

## Full desk (1200 × 600 mm)

Same electronics; changes are mechanical:

- Longer rails (1200 mm Y travel needs support — use supported rails or
  extrusion-mounted MGN15), second Y motor slaved for racking resistance.
- Thin inlay panel over the charging zone in an otherwise normal desktop.
- Bigger PSU headroom is not needed (still one coil), but add the fan.
- Expect **$180–320** in parts plus the desk itself, again assuming a
  reused PC; buying one adds up to $60 more.

## What NOT to buy

- Qi modules with no accessible status/detection signal — the sensor
  half of the hybrid is blind without it.
- Cloud cameras or anything that uploads frames: coordinates only,
  processed locally on the PC.
- Metal desktop panels or metal-flake finishes over the charging zone.
- Oversized motors (NEMA 23): heavier carriage, more noise, no benefit.
