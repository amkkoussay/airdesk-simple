# DeskQi — the desk that charges your phone anywhere

> **Status: concept + design + firmware draft + simulator. Design and
> simulation only: not built, not tested on hardware, and no hardware
> test is planned.** There is no budget for building or testing this, so
> nothing here claims measured charging performance — every number below
> is from simulation, with its assumptions stated. This project is
> published in stages: one addition at a time, with the plan and progress
> below kept honest and up to date.

## Progress

```
DeskQi overall   ██████░░░░░░░░░░░░░░  30%
```

| Stage | State |
| --- | --- |
| 1. Concept, mechanical design, BOM, wiring, safety notes | ✅ Published |
| 2. Simple ESP32 firmware draft (homing, camera centre, light align, scan fallback, thermal cutoff) | ✅ Published |
| 3. Simulator v3 — camera + sensor hybrid vs sensor search | ✅ Published |
| 4. PC processing unit design (weak PC brain: OXY coordinates, decisions, ESP32 commands) | ✅ Published (this round, design) |
| 5. Modular firmware (camera, motion, search, alignment, safety, calibration, CLI) | ⏳ Next additions |
| 6. Host test suite for the firmware logic | ⏳ Planned |
| 7. Camera centre-estimation design (desk-plane calibration, privacy) | ⏳ Planned |
| 8. Concept renders | ⏳ Planned |
| 9. Full-size desk design | ⏳ Planned |

No stage builds or tests hardware: that is a deliberate, stated limit of
this project, not a step that is coming later.

## The idea

Wireless chargers force you to place your phone on one exact spot. DeskQi
flips the problem: instead of a fixed coil, **one Qi charging coil moves
under the desktop on a two-axis (XY) gantry**. You drop your phone anywhere
on the desk, the desk finds it, slides the coil underneath it, and charging
starts — no pad, no alignment, no cable.

**How it finds the phone — camera + PC + sensor hybrid.** A camera above
the desk sees the phone. A weak PC (8 GB RAM is plenty) does all the
processing and decision-making, like a small server for the desk: it
detects the phone, computes its centre in desk-plane coordinates (the
desk is a numbered OXY plane, in millimetres), and commands the ESP32
over serial. The motors drive the coil straight to those coordinates,
so it ends up exactly under the phone's centre. Then the sensor half
takes over: the Qi module's receiver-detection signal confirms a
receiver is really there and a light fine-tune settles the last few
millimetres — the camera sees the phone's outline, not the receiver
coil inside it, so the Qi signal gets the final say. If the camera fix
is wrong or missing, the desk falls back to searching with the Qi
signal (capacitive-zone prioritised, then a full surface scan).
The PC is there because it is simply better at seeing than a
microcontroller — room for a real detector and multi-frame averaging
for accurate coordinates — and an old weak PC is
cheap. Power, stated honestly: Qi charging delivers only about
5–15 W to the phone, while a weak PC draws tens of watts — so the PC,
not the charging, is the big load, roughly 2–4× the energy that
reaches the phone. And a PC that watches the camera all the time
draws that day and night. Sleep/wake behaviour (when the PC may sleep,
what wakes it, how fast it must react) is therefore part of the design
still to be done, not a solved detail.

The concept is inspired by the "AirPower" idea Apple explored and abandoned,
and by HTX Studio's AirDesk build, which proved a moving-coil desk is
possible. DeskQi is an open, documented take on that idea.

## How it works (30 seconds)

1. **See** — the camera above the desk sees the phone; the weak PC
   detects it, computes its centre coordinates (x, y) in the desk plane,
   and waits until the fix is stable. Frames are processed locally on
   the PC; only the centre coordinates are sent to the ESP32, no image
   is stored.
2. **Drive** — the PC commands the ESP32 (`centre X Y CONF`, `scan`),
   which drives two stepper motors that move the Qi coil carriage
   directly under the reported centre. No scanning. The PC ignores
   jitter while charging, re-drives only if the phone clearly moved,
   and parks the carriage when the phone is lifted.
3. **Confirm + light-align** — the Qi module pings; when the phone's
   receiver answers, the carriage probes a small 4×4 grid around the
   centre and settles on the strongest coupling. If nothing answers, it
   spirals locally around the fix, then falls back to a sensor search.
4. **Charge** — the Qi transmitter stays enabled under the phone. A
   temperature sensor watches the coil; if it gets too hot, charging pauses.
5. **Release** — when the phone is lifted (coupling lost), the carriage
   parks itself and the desk goes back to sleep.

Full explanation: [docs/how-it-works.md](docs/how-it-works.md)

## What's published now

| Path | What it is |
| --- | --- |
| `docs/design.md` | Mechanical design: dimensions, gantry, materials, desktop constraints, camera placement |
| `docs/how-it-works.md` | The camera + sensor algorithm and system behaviour, step by step |
| `docs/bom.md` | Bill of materials for the 40×30 cm design and the full desk |
| `docs/wiring.md` | Pin map and wiring between ESP32, drivers, motors, Qi module, sensors |
| `docs/safety.md` | Heat, foreign objects, power, mechanical and camera-privacy rules |
| `firmware/deskqi/deskqi.ino` | Simple ESP32 Arduino firmware draft (camera centre + light align + scan fallback) |
| `simulation/simulate.py` | Simulator v3: camera + light align vs zone vs serpentine vs spiral |
| _(no `pc/` path yet)_ | PC processing unit: design published this round; code + tests still local, unpublished |

## This round's addition: the PC processing unit (design)

This round publishes the PC unit's design: the weak-PC brain that
turns camera detections into OXY centre coordinates, decides when a
fix is stable, and commands the ESP32 (`centre X Y CONF`, `scan`,
`park`). Its code and host tests exist in the author's local copy and
are **not published yet** — there is no `pc/` path in this repo this
round, so a reader cannot inspect or run them; they arrive in a later
round, one addition at a time.

## Previous round: simulator v3 (camera + sensor)

The simulator now models the hybrid: PC-computed camera centre
coordinates (assumed 0.8 s capture+processing latency on the weak PC,
10 mm centre error per axis). The 0.8 s is an **unmeasured, load-bearing
assumption**: no detector or PC hardware is specified, and nothing has
been timed. In the model it is a single lump added once, so every extra
second of real latency adds a second to the camera strategy's times
below — and a real detector needing several frames to tell a phone from
a hand would spend more than one lump. Treat the camera column as
conditional on that assumption, the same way the Qi probe dwell is → drive straight
there → Qi confirm → light 4×4-probe alignment, with local-spiral and
zone-search fallbacks. All strategies face the same 500 random phone
positions (paired trials, seed 7, assumed 28 mm detection radius —
simulation only, not hardware):

```bash
python3 simulation/simulate.py --compare --trials 500 --seed 7
python3 simulation/simulate.py --strategy camera --phone-x 312 --phone-y 148
python3 simulation/simulate.py --compare --trials 500 --seed 7 --dwell-s 1.0
```

| Strategy | Found | Mean time | Worst | Mean align error |
| --- | --- | --- | --- | --- |
| **Camera + light align** | **500/500** | **13.2 s** | 18.1 s | 6.4 mm |
| Zone sensor search | 500/500 | 43.8 s | 53.3 s | 3.4 mm |
| Serpentine scan | 500/500 | 75.6 s | 120.5 s | 3.3 mm |
| Spiral scan | 500/500 | 75.0 s | 121.5 s | 3.5 mm |

Camera + light align is about **3.3× faster** than the best sensor-only
search, at the cost of alignment accuracy (6.4 mm vs 3.4 mm mean error —
the light align probes less, on purpose). The gap widens if Qi detection
is slow: with a 1.0 s probe dwell instead of 0.15 s, camera + light align
takes 27.7 s against 100.0 s for zone search, because it probes ~17 times
instead of ~66. The sensitive assumption is the camera's centre error:
the camera sees the phone outline, not the receiver coil inside it.

## Roadmap — one addition at a time

- [x] Concept, mechanical design, BOM, wiring plan, safety notes
- [x] Simple firmware draft (homing, camera centre, light align, scan fallback, thermal cutoff, serial commands)
- [x] Simulator v3 with camera + sensor hybrid
- [x] PC processing unit design: weak-PC brain (OXY calibration, phone-picking, stability/move/park decisions, ESP32 serial commands) ← **this round** (design only; code + tests still local)
- [ ] Modular firmware core (types, config, camera fix, motion planner)
- [ ] Search + alignment modules matching the simulator strategies
- [ ] Safety monitors + calibration + serial CLI
- [ ] Host test suite (firmware logic vs fake HAL)
- [ ] Camera centre-estimation design (calibration, occlusion, privacy)
- [ ] Concept renders
- [ ] Full-size desk design

Building or hardware-testing any of this is **not** on the roadmap.

## Honest limitations

- **Design + simulation only.** Not built, not tested on hardware, and no
  hardware test is planned — there is no budget for it. Timings, detection
  behaviour and charging performance are simulated under stated
  assumptions, not measured.
- The camera must see the desk surface from above, and it sees the phone's
  outline, not the receiver coil inside it — centre error is the main
  accuracy limit, which is why the Qi signal confirms and light-aligns.
  A hand or laptop covering the phone means no fix and a sensor-search
  fallback. Frames are processed locally on the PC and only coordinates
  are sent; see [docs/safety.md](docs/safety.md) for the privacy rules.
  The PC is one more box beside the desk — an old weak one is the point
  (8 GB RAM is plenty) — and its detector model is bring-your-own: this
  project designs the decision logic around it, it does not ship a
  trained model. Telling the phone apart from a hand or a laptop is
  therefore an **assumption carried in the detector's JSON detections**
  (label + confidence + box), supplied by whatever detector the builder
  plugs in — it is not something this project demonstrates. Likewise
  the PC unit's host tests are local and unpublished this round, so a
  reader cannot verify them yet.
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
- Even with the camera, locating takes seconds in simulation, not instant.
  That is the trade for "anywhere".
- This is a hobby design, not a certified product. Read
  [docs/safety.md](docs/safety.md) before powering anything.

## License

MIT — see [LICENSE](LICENSE). Build it, remix it, credit appreciated.
