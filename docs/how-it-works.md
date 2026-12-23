# How DeskQi works

> Design + simulation only: not built, not tested on hardware, and no
> hardware test is planned. Everything below describes the intended
> behaviour and the simulator model, not measured behaviour.

## The problem with fixed wireless chargers

A Qi charger couples power between a transmitter coil and the receiver coil
inside the phone. Coupling is only good when the two coils are close and
roughly aligned. Fixed pads solve this by making **you** do the alignment.
Grid-of-coils desks solve it with dozens of coils, most of them idle, all of
them heating and interfering.

DeskQi's answer: **one coil that comes to the phone.**

## Locating the phone: camera + sensor hybrid

Searching for the phone by sweeping the coil and probing is slow — tens of
seconds in simulation, worse if the Qi module's detection signal is slow to
answer. So DeskQi does not search first. It looks:

1. **Camera + PC (coordinates).** A camera above the desk sees the phone.
   A weak PC (8 GB RAM is plenty) does all the processing and
   decision-making, like a small server for the desk: it receives JSON
   detections from a builder-supplied detector model (telling the phone
   apart from a hand or a laptop is that detector's job — an assumption
   in its output, not something this project demonstrates), averages several
   frames until the fix is stable, and computes the centre in desk-plane
   coordinates. The desk surface is a numbered OXY plane (origin at the
   home corner, millimetres), so the PC sends the ESP32 one point:
   "the phone centre is at (x, y)" (`centre X Y CONF`, then `scan`).
   Frames are processed locally on the PC; only the centre coordinates
   (plus a confidence) cross to the ESP32, and no image is stored.
2. **Motors (drive straight there).** The ESP32 drives the carriage
   directly under the reported centre. No scanning, no probing on the
   way. The PC ignores jitter while charging, re-drives only if the
   phone clearly moved, and parks the carriage when the phone is lifted.
3. **Sensor (confirm + light align).** The camera sees the phone's
   outline, not the receiver coil inside it, so its centre is an estimate.
   At the coordinates, the Qi module pings: if the receiver answers, the
   carriage probes a small 4×4 grid around the centre and settles on the
   strongest coupling. That light alignment is deliberately cheap — the
   camera already did the locating.
4. **Fallbacks.** If nothing answers at the coordinates (wrong fix, phone
   moved, hand was covering it), the carriage spirals locally around the
   fix. If that fails, or there is no usable camera fix at all, it falls
   back to searching with the Qi signal: capacitive-zone prioritised, then
   a full serpentine surface scan.

In simulation (500 paired trials, stated assumptions in the README),
camera + light align locates in ~13 s against ~44 s for the best
sensor-only search, with somewhat worse final alignment error. The trade
is explicit: speed from the camera, truth from the sensor.

## System states

```
IDLE ──phone seen──▶ CAMERA_LOCATE ──receiver confirmed──▶ LIGHT-ALIGN ──▶ CHARGING
  ▲                        │ no answer                        │ phone lifted
  │                        ▼                                  ▼
  │                   LOCAL SPIRAL ──▶ SENSOR SEARCH        PARK
  └───────────────────────────────────────────────────────────┘
        any state ──over-temp / fault──▶ FAULT (coil off, needs reset)
```

### 1. IDLE / PARK
Coil carriage parked at a corner, Qi module off, motors de-energised
(drivers disabled) so the desk is silent and cool.

### 2. CAMERA_LOCATE
The camera reports the phone centre (x, y) and a confidence. The firmware
rejects fixes that are stale, low-confidence, or outside the coil's travel
area, and drives straight to usable ones. At the centre it probes the Qi
module once: most Qi transmitter modules expose a status signal (LED pin,
or a dedicated pin on smarter modules) that changes when a valid receiver
is coupled. That signal is the confirmation half of the hybrid — assumed
here, not verified on any specific module.

### 3. LIGHT-ALIGN (lock-on)
On confirmation, the carriage probes a 4×4 grid over ±15 mm around the
centre and moves to the score-weighted centroid of the detecting points.
With a yes/no detection signal, that is the centre of the yes-region.
The full sensor-search path uses a denser grid plus hill-climbing instead,
because it has no camera estimate to start from.

### 4. CHARGING
Qi module stays enabled. The firmware monitors:

- **Coupling**: if detection drops for more than a few seconds, the phone
  was lifted or slid away → go to PARK (or re-locate once).
- **Temperature**: NTC on the coil. Above the cutoff (default 55 °C) the
  module is disabled until it cools below the resume threshold. Wireless
  charging is lossy; heat is normal, runaway heat is not.
- **Time**: optional session cap so a forgotten phone doesn't cook.

### 5. PARK
Carriage returns home, module off, drivers disabled.

## Why not just use magnets (MagSafe-style)?

Magnetic alignment needs the phone to have the magnet ring and still fixes
the charging spot. DeskQi works with any Qi phone, anywhere on the surface.
The trade: a camera above the desk, a mechanism to build, and seconds of
locating time.

## The simulator

`simulation/simulate.py` models exactly this algorithm on a 340×240 mm
coil-travel area: camera centre error and latency, direct drive, Qi
confirmation, light alignment, and the spiral/zone/serpentine fallbacks.
Run `--compare` to see all strategies on the same phone positions. It
simulates the algorithm under stated assumptions, not electromagnetics and
not a real camera.
