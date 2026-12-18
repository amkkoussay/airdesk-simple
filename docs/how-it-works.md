# How AirDesk works

## The problem with fixed wireless chargers

A Qi charger couples power between a transmitter coil and the receiver coil
inside the phone. Coupling is only good when the two coils are close and
roughly aligned. Fixed pads solve this by making **you** do the alignment.
Grid-of-coils desks solve it with dozens of coils, most of them idle, all of
them heating and interfering.

AirDesk's answer: **one coil that comes to the phone.**

## System states

```
IDLE ──phone placed──▶ SEARCH ──receiver found──▶ FINE-TUNE ──▶ CHARGING
  ▲                        │                                      │
  │                        └── not found ──▶ IDLE (report)        │ phone lifted
  └──────────────────────────── PARK ◀────────────────────────────┘
        any state ──over-temp / fault──▶ FAULT (coil off, needs reset)
```

### 1. IDLE / PARK
Coil carriage parked at a corner, Qi module off, motors de-energised
(drivers disabled) so the desk is silent and cool.

### 2. SEARCH (coarse scan)
On trigger, the carriage visits a grid of probe points across the charging
area (default: every 30 mm). At each point it enables the Qi module briefly
and reads the module's receiver-detection output:

- Most Qi transmitter modules expose a status signal (LED pin, or a
  dedicated pin on smarter modules) that changes when a valid receiver is
  coupled. **This signal is the eyes of the whole system** — verify your
  module exposes it before building the gantry (bench test in the roadmap).
- Probe dwell is short (~150–300 ms) so a full 400×300 scan is a few
  seconds, not minutes.

The scan is serpentine (boustrophedon) to minimise travel: left-to-right on
one row, right-to-left on the next.

### 3. FINE-TUNE (lock-on)
When a probe point reports a receiver, the carriage spirals/steps around
that point in 5 mm increments, re-probing, and settles where detection is
strongest/most stable. If the module only gives a yes/no signal, "strongest"
means the centre of the yes-region: probe the four neighbours and move
toward the middle of the region that still detects.

### 4. CHARGING
Qi module stays enabled. The firmware monitors:

- **Coupling**: if detection drops for more than a few seconds, the phone
  was lifted or slid away → go to PARK (or re-search once).
- **Temperature**: NTC on the coil. Above the cutoff (default 55 °C) the
  module is disabled until it cools below the resume threshold. Wireless
  charging is lossy; heat is normal, runaway heat is not.
- **Time**: optional session cap so a forgotten phone doesn't cook.

### 5. PARK
Carriage returns home, module off, drivers disabled.

## Why not just use magnets (MagSafe-style)?

Magnetic alignment needs the phone to have the magnet ring and still fixes
the charging spot. AirDesk works with any Qi phone, anywhere on the surface.
The trade: search takes a few seconds and there's a mechanism to build.

## The simulator

`simulation/simulate.py` models exactly this algorithm on a 400×300 mm area:
coarse serpentine scan, detection radius, fine-tune spiral. Run it to see
probe counts and travel distance for different phone positions and scan
steps before committing to hardware parameters.
