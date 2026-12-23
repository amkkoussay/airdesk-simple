# DeskQi — mechanical design

## Design goal

A desk surface where a phone charges **anywhere**, achieved by moving a
single Qi transmitter coil under the desktop to wherever the phone is,
instead of fixing many coils in a grid.

Two sizes are documented:

| | Small design | Full desk |
| --- | --- | --- |
| Charging area | 400 × 300 mm | 1200 × 600 mm |
| Purpose | Design + simulation reference size | Real desk |
| Gantry | 2 rails + 1 cross rail | Same, longer rails, 2 X motors |
| Desktop | 5 mm acrylic or plywood sheet | Thin top panel over a hollow frame |
| Camera + PC | Camera above the surface sees the whole charging area; weak PC (8 GB RAM) beside the desk does all processing/commands | Same, wider field of view |

> Design + simulation only: not built, not tested on hardware, and no
> hardware test is planned. Sizes below are design parameters, not a
> build log.

## The desktop is the hard constraint

Qi coupling falls off fast with distance. The stack between coil and phone
must be thin and non-metallic:

- Top panel: **3–5 mm** acrylic, MDF, or plywood. No metal, no carbon fibre,
  no thick solid wood over the charging area.
- Coil-to-panel gap: keep the carriage riding **1–2 mm** under the panel.
- Phone case: thin cases are fine; metal plates / magnetic rings off-centre
  can confuse detection and shift the receiver coil away from the
  phone outline centre the camera reports.

A full desk can cheat: a normal thick desktop with a **thin inlay panel**
(acrylic/wood veneer over a routed pocket) covering the charging zone, so
the desk still looks and feels solid.

## Gantry layout

```
        X rail (fixed, top edge)
   ┌──────────────────────────────┐
   │  ════════════════════════    │ ← cross rail moves in Y
   │        [coil carriage]       │ ← carriage moves in X along cross rail
   │                              │
   │                              │
   └──────────────────────────────┘
        X rail (fixed, bottom edge)
```

- **Y axis**: one stepper drives the cross rail along two side rails
  (belt or lead screw). Small design: single motor + belt loop to both sides,
  or one lead screw and a free-sliding opposite side.
- **X axis**: one stepper on the cross rail drives the coil carriage
  left/right with a belt.
- **Rails**: MGN12 linear rails (smooth, quiet) or 8 mm smooth rods with
  LM8UU bearings (cheaper). Drawer slides are the cheap option.
- **Motors**: NEMA 17 steppers (42×42 mm). Plenty of torque; run them slow
  and quiet with TMC2209 drivers in StealthChop mode.
- **Homing**: one microswitch or optical endstop per axis at the (0,0)
  corner. Every power-up homes before anything else.
- **Cable management**: the Qi module rides on the carriage, so its power
  cable flexes. Use a cable chain (drag chain) on X and a loose service
  loop on Y, or flat flexible cable. Strain-relieve both ends.

## Coil carriage

- Qi transmitter module (coil + driver board) mounted flat, coil facing up.
- Ferrite sheet under the coil (most modules include it) to shield the
  mechanism below and shape the field upward.
- NTC thermistor taped to the coil edge for the thermal cutoff.
- Small fan or passive vents in the desk cavity — charging makes heat and
  the cavity is enclosed. See safety.md.

## Frame and enclosure

- Small design: aluminium extrusion (2020) rectangle, acrylic top, open
  bottom.
- Full desk: hollow torsion-box top (two thin skins + internal ribs outside
  the charging zone), legs of your choice, electronics bay at the back with
  ventilation slots.
- Keep metal frame members **outside** the coil travel area where possible;
  metal near the coil detunes it and can heat up (foreign-object effect).

## Locating the phone: camera + sensor

Primary locator is a **camera above the desk plus a weak PC** (8 GB RAM
is plenty) acting as the desk's processing unit / small server. The camera
sees the phone; the PC detects it, computes its centre in desk-plane
(OXY) coordinates, decides when the fix is stable, and sends that one
point to the ESP32 firmware (`centre X Y CONF`, then `scan`); the carriage
drives straight under the centre and the Qi receiver-detection signal
confirms + light-aligns. A PC is used because it is simply better at
seeing than a microcontroller — room for a real detector and
multi-frame averaging — while an old weak PC is cheap. Two honest
limits ride along: phone-vs-hand/laptop discrimination is assumed in
the builder-supplied detector's JSON output, not demonstrated here;
and power-wise the PC is the big load, not the charging — Qi delivers
about 5–15 W to the phone while the PC draws tens of watts (roughly
2–4× the energy reaching the phone), day and night if it always
watches the camera. Sleep/wake behaviour still has to be designed.
Design constraints:

- The camera must see the whole charging area from above (ceiling, shelf,
  or a desk-mounted arm), with the desk plane calibrated into millimetre
  coordinates. A hand, laptop, or book covering the phone means no fix.
- Frames are processed locally on the PC; only centre coordinates and a
  confidence are sent to the ESP32. No image is stored (see safety.md).
- The camera sees the phone outline, not the receiver coil inside it, so
  its centre carries error — that is why the Qi signal still confirms.

Fallbacks when there is no usable camera fix, in order:

1. Local spiral around the reported fix, probing with the Qi signal.
2. Capacitive touch grid (e.g. MPR121 electrodes under the panel) —
   presence per zone, narrows the sensor search area.
3. Full serpentine surface scan with the Qi signal.
4. Manual trigger — a button or serial command (`centre X Y`, then `scan`).

## Dimensions that matter

- Travel must cover the whole charging area **minus** half the coil width at
  each edge (coil centre range = area − coil diameter).
- Default firmware geometry: 400×300 mm area, coil centre travel
  340×240 mm, coarse scan step 30 mm, light-align grid 4×4 over ±15 mm.
- Steps/mm depends on your pulleys/screws — set `STEPS_PER_MM_X/Y` in the
  firmware after measuring. GT2 belt + 20-tooth pulley + 1/16 microstepping
  = 80 steps/mm; T8 lead screw (8 mm lead) + 1/16 = 400 steps/mm.
