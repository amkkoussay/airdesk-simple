# DeskQi — the desk that charges your phone anywhere

> **Status: concept + design + firmware draft + simulator. Not built, not
> tested on hardware yet.** Nothing here claims measured charging
> performance. This project is published in stages: one addition at a time,
> with the plan and progress below kept honest and up to date.

## Progress

```
DeskQi overall   ██████░░░░░░░░░░░░░░  30%
```

| Stage | State |
| --- | --- |
| 1. Concept, mechanical design, BOM, wiring, safety notes | ✅ Published |
| 2. Simple ESP32 firmware draft (homing, scan, lock, thermal cutoff) | ✅ Published |
| 3. Search simulator v2 — zone-prioritised strategy | ✅ Published (this round) |
| 4. Modular firmware (motion, search, alignment, safety, calibration, CLI) | ⏳ Next additions |
| 5. Host test suite for the firmware logic | ⏳ Planned |
| 6. Bench test: one Qi module + ESP32, receiver detection verified | ⏳ Planned |
| 7. 40×30 cm prototype gantry, phone found and charged, timings measured | ⏳ Planned |
| 8. Full-size desk version | ⏳ Planned |

## The idea

Wireless chargers force you to place your phone on one exact spot. DeskQi
flips the problem: instead of a fixed coil, **one Qi charging coil moves
under the desktop on a two-axis (XY) gantry**. You drop your phone anywhere
on the desk, the desk finds it, slides the coil underneath it, and charging
starts — no pad, no alignment, no cable.

The concept is inspired by the "AirPower" idea Apple explored and abandoned,
and by HTX Studio's AirDesk build, which proved a moving-coil desk is
possible. DeskQi is an open, documented, buildable take on that idea,
starting from a small prototype you can actually finish.

## How it works (30 seconds)

1. **Detect** — a grid of capacitive touch zones under the desktop (or a
   manual trigger in v1) notices a phone was placed on the surface.
2. **Search** — the ESP32 drives two stepper motors that sweep the Qi coil
   carriage across the desk area, zone by zone, coarse to fine.
3. **Lock** — at each candidate point the Qi module pings; when the phone's
   receiver answers, the carriage fine-tunes around that point for the
   strongest coupling, then stops.
4. **Charge** — the Qi transmitter stays enabled under the phone. A
   temperature sensor watches the coil; if it gets too hot, charging pauses.
5. **Release** — when the phone is lifted (coupling lost), the carriage
   parks itself and the desk goes back to sleep.

Full explanation: [docs/how-it-works.md](docs/how-it-works.md)

## What's published now

| Path | What it is |
| --- | --- |
| `docs/design.md` | Mechanical design: dimensions, gantry, materials, desktop constraints |
| `docs/how-it-works.md` | The search algorithm and system behaviour, step by step |
| `docs/bom.md` | Bill of materials for the 40×30 cm prototype and the full desk |
| `docs/wiring.md` | Pin map and wiring between ESP32, drivers, motors, Qi module, sensors |
| `docs/safety.md` | Heat, foreign objects, power and mechanical safety rules |
| `firmware/airdesk/airdesk.ino` | Simple ESP32 Arduino firmware draft (folder rename pending) |
| `simulation/simulate.py` | Search simulator v2: serpentine vs spiral vs zone strategies |

## This round's addition: simulator v2

The simulator now compares three search strategies on the same trial set.
The new **zone** strategy uses the capacitive touch grid to start searching
where the phone most likely is, instead of sweeping the whole desk.

```bash
python3 simulation/simulate.py --compare --trials 200 --seed 7
python3 simulation/simulate.py --strategy zone --phone-x 312 --phone-y 148
```

Measured in simulation (200 random phone positions, seed 7, assumed 28 mm
detection radius — simulation only, not hardware):

| Strategy | Found | Mean search | Worst | Mean align error |
| --- | --- | --- | --- | --- |
| Serpentine | 200/200 | 79.3 s | 118.8 s | 3.1 mm |
| Spiral | 200/200 | 72.2 s | 119.2 s | 3.2 mm |
| **Zone** | **200/200** | **43.9 s** | **56.7 s** | 3.4 mm |

Zone search is about 1.8× faster on average. Search speed is still the
known weak point; the bench test will show what real detection looks like.

## Roadmap — one addition at a time

- [x] Concept, mechanical design, BOM, wiring plan, safety notes
- [x] Simple firmware draft (homing, scan, lock, thermal cutoff, serial commands)
- [x] Simulator v2 with zone-prioritised search ← **this round**
- [ ] Modular firmware core (types, config, motion planner)
- [ ] Search + alignment modules matching the simulator strategies
- [ ] Safety monitors + calibration + serial CLI
- [ ] Host test suite (firmware logic vs fake HAL)
- [ ] Concept renders
- [ ] Bench test: Qi receiver detection signal verified on real hardware
- [ ] 40×30 cm prototype built, phone found and charged, timings measured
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
- Search takes tens of seconds in simulation, not instant. That is the
  trade for "anywhere".
- This is a hobby prototype design, not a certified product. Read
  [docs/safety.md](docs/safety.md) before powering anything.

## License

MIT — see [LICENSE](LICENSE). Build it, remix it, credit appreciated.
