# AirDesk — the desk that charges your phone anywhere

> **Status: concept + design + firmware draft. Not built, not tested on hardware yet.**
> This is a simple initial version: a design draft, ESP32 firmware draft, a Python
> simulator of the search algorithm, and build notes. The physical
> prototype is the next step — nothing here claims measured charging performance.

## The idea

Wireless chargers force you to place your phone on one exact spot. AirDesk
flips the problem: instead of a fixed coil, **one Qi charging coil moves
under the desktop on a two-axis (XY) gantry**. You drop your phone anywhere
on the desk, the desk finds it, slides the coil underneath it, and charging
starts — no pad, no alignment, no cable.

The concept is inspired by the "AirPower" idea Apple explored and abandoned,
and by HTX Studio's AirDesk build, which proved a moving-coil desk is
possible. This project is an open, documented, buildable take on that idea,
starting from a small prototype you can actually finish. (Working title —
a distinct name of its own is still to be chosen.)

## How it works (30 seconds)

1. **Detect** — a grid of capacitive touch zones under the desktop (or a
   manual trigger in v1) notices a phone was placed on the surface.
2. **Search** — the ESP32 drives two stepper motors that sweep the Qi coil
   carriage across the desk area in a coarse-to-fine pattern.
3. **Lock** — at each candidate point the Qi module pings; when the phone's
   receiver answers (foreign-object / receiver detection signal from the
   module), the carriage fine-tunes around that point for the strongest
   coupling, then stops.
4. **Charge** — the Qi transmitter stays enabled under the phone. A
   temperature sensor watches the coil; if it gets too hot, charging pauses.
5. **Release** — when the phone is lifted (coupling lost), the carriage
   parks itself and the desk goes back to sleep.

Full explanation: [docs/how-it-works.md](docs/how-it-works.md)

## What's in this repo

| Path | What it is |
| --- | --- |
| `docs/design.md` | Mechanical design: dimensions, gantry, materials, desktop constraints |
| `docs/how-it-works.md` | The search algorithm and system behaviour, step by step |
| `docs/bom.md` | Bill of materials for the 40×30 cm prototype and the full desk |
| `docs/wiring.md` | Pin map and wiring between ESP32, drivers, motors, Qi module, sensors |
| `docs/safety.md` | Heat, foreign objects, power and mechanical safety rules |
| `firmware/airdesk/airdesk.ino` | ESP32 Arduino firmware: homing, scanning, lock-on, thermal cutoff, serial console |
| `simulation/simulate.py` | Python simulator of the search pattern — run it before buying anything |

## Try the simulator first

```bash
python3 simulation/simulate.py
python3 simulation/simulate.py --phone-x 312 --phone-y 148
python3 simulation/simulate.py --random --seed 7
```

It simulates the coarse scan + fine lock-on over a 400×300 mm area and
reports how many probe points and how much travel the search needs.

## Roadmap

- [x] Concept, mechanical design, BOM, wiring plan
- [x] Firmware draft (homing, scan, lock, thermal cutoff, serial commands)
- [x] Search-algorithm simulator
- [ ] Bench test: one Qi module + ESP32, receiver detection signal verified
- [ ] 40×30 cm prototype gantry built and homing reliably
- [ ] Phone found and charged on the prototype, timings measured
- [ ] Full-size desk version

## Honest limitations

- Your phone must support Qi wireless charging. Many budget phones do not
  (for example the TECNO SPARK 30 5G is wired-only, 18 W USB-C). For those,
  add a thin **USB-C Qi receiver pad**: it plugs into the phone's USB-C port
  and sits between the phone back and its case, so the desk's coil has a
  receiver to find. Expect slower charging than wired (typically 5–10 W
  class), the USB-C port stays occupied while it is fitted, and the pad
  adds a little heat — centre it on the phone back and keep the case thin
  and non-metallic.
- The desktop above the coil must be thin (≤ ~5 mm of wood/plastic/acrylic)
  and non-metallic, or coupling collapses.
- One coil = one phone at a time. Multi-phone needs multiple carriages.
- Search takes seconds, not instant. That is the trade for "anywhere".
- This is a hobby prototype design, not a certified product. Read
  [docs/safety.md](docs/safety.md) before powering anything.

## License

MIT — see [LICENSE](LICENSE). Build it, remix it, credit appreciated.

Simulator check (500 random phone positions, assumed 28 mm detection
radius): found 500/500, mean search ≈ 33 s, worst ≈ 57 s, mean alignment
error ≈ 4.5 mm. Search speed is the known weak point — narrowing the scan
with capacitive zone detection (v2) is the planned fix.
