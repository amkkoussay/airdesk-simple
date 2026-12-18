# AirDesk — mechanical design

## Design goal

A desk surface where a phone charges **anywhere**, achieved by moving a
single Qi transmitter coil under the desktop to wherever the phone is,
instead of fixing many coils in a grid.

Two sizes are documented:

| | Prototype v1 | Full desk |
| --- | --- | --- |
| Charging area | 400 × 300 mm | 1200 × 600 mm |
| Purpose | Prove search + lock + charge | Real desk |
| Gantry | 2 rails + 1 cross rail | Same, longer rails, 2 X motors |
| Desktop | 5 mm acrylic or plywood sheet | Thin top panel over a hollow frame |

**Build the prototype first.** Every hard problem (receiver detection,
coupling through the top, heat, homing repeatability) exists at 40×30 cm.

## The desktop is the hard constraint

Qi coupling falls off fast with distance. The stack between coil and phone
must be thin and non-metallic:

- Top panel: **3–5 mm** acrylic, MDF, or plywood. No metal, no carbon fibre,
  no thick solid wood over the charging area.
- Coil-to-panel gap: keep the carriage riding **1–2 mm** under the panel.
- Phone case: thin cases are fine; metal plates / magnetic rings off-centre
  can confuse detection — test with your own phone early.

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
  (belt or lead screw). Prototype: single motor + belt loop to both sides,
  or one lead screw and a free-sliding opposite side.
- **X axis**: one stepper on the cross rail drives the coil carriage
  left/right with a belt.
- **Rails**: MGN12 linear rails (smooth, quiet) or 8 mm smooth rods with
  LM8UU bearings (cheaper). Prototype can use drawer slides for v0.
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

- Prototype: aluminium extrusion (2020) rectangle, acrylic top, open bottom
  for debugging.
- Full desk: hollow torsion-box top (two thin skins + internal ribs outside
  the charging zone), legs of your choice, electronics bay at the back with
  ventilation slots.
- Keep metal frame members **outside** the coil travel area where possible;
  metal near the coil detunes it and can heat up (foreign-object effect).

## Detection of "phone placed"

v1 (prototype): manual trigger — a button or serial command starts the
search. Simple, debuggable.

v2 options, in order of practicality:

1. Capacitive touch grid (e.g. MPR121 electrodes under the panel) — detects
   a hand/phone presence per zone, narrows the search area.
2. Periodic low-power Qi ping from the parked position only detects phones
   near park — not enough alone.
3. Load cells in the desk feet — detects weight change, not position.

The firmware is written so the trigger source is one function
(`phonePlacedTrigger()`), easy to swap.

## Dimensions that matter

- Travel must cover the whole charging area **minus** half the coil width at
  each edge (coil centre range = area − coil diameter).
- Default firmware geometry: 400×300 mm area, coil centre travel
  340×240 mm, coarse scan step 30 mm, fine step 5 mm.
- Steps/mm depends on your pulleys/screws — set `STEPS_PER_MM_X/Y` in the
  firmware after measuring. GT2 belt + 20-tooth pulley + 1/16 microstepping
  = 80 steps/mm; T8 lead screw (8 mm lead) + 1/16 = 400 steps/mm.
