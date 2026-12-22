#!/usr/bin/env python3
"""DeskQi simulator v3 — camera + sensor hybrid vs sensor search.

Strategies compared:
  camera     : PRIMARY. A camera above the desk sees the phone, computes
               its centre in desk-plane (OXY) coordinates, and the coil
               drives straight there. The Qi signal confirms and a light
               4x4-probe alignment settles the last millimetres. A wrong
               fix falls back to a local spiral, then to zone search.
  zone       : fallback. Capacitive zone grid prioritises a spiral in the
               hot zone, serpentine fallback (firmware zonePrioritisedScan)
  serpentine : v1 full-surface coarse scan (baseline)
  spiral     : expanding spiral from desk centre

Motion time uses the same trapezoidal profile as motion.h (accel-limited,
not constant speed), probing costs dwell time, and alignment is the
firmware's score-weighted centroid (+ pattern-search hill climb for the
full align) over a Gaussian coupling field, with optional noise.

This simulates the algorithm, not electromagnetics, and not a camera:
centre error (sigma), capture latency and detection radius are stated
assumptions. DeskQi is design + simulation only — not built, not tested
on hardware, and no hardware test is planned.

Usage:
    python3 simulate.py --compare --trials 500 --seed 7
    python3 simulate.py --trials 500 --strategy camera
    python3 simulate.py --trials 500 --strategy camera --dwell-s 1.0
    python3 simulate.py --phone-x 312 --phone-y 148 --strategy camera
"""

import argparse
import math
import random
import statistics
import sys

TRAVEL_X, TRAVEL_Y = 340.0, 240.0
SCAN_STEP = 30.0
FINE_RADIUS, FINE_STEP = 32.0, 12.0
DETECT_RADIUS = 28.0       # score>0.35 within ~28 mm (Gaussian sigma)
PROBE_DWELL_S = 0.15
SCAN_SPEED, FINE_SPEED, ACCEL = 120.0, 45.0, 350.0
ZONE_COLS, ZONE_ROWS = 8, 6
CAMERA_LATENCY_S = 0.8     # capture + detect centre + settle (assumed)
CAMERA_SIGMA_MM = 10.0     # centre error per axis (assumed; outline != coil)
LIGHT_RADIUS, LIGHT_STEP = 15.0, 10.0   # 4x4 light-align grid (firmware)
LOCAL_RADIUS = 120.0       # spiral fallback around a wrong camera fix


def move_time(dist, vmax, accel=ACCEL):
    """Trapezoidal profile duration, same math as motion.h planMove."""
    if dist <= 0:
        return 0.0
    t_acc = vmax / accel
    if accel * t_acc * t_acc >= dist:      # triangular
        return 2 * math.sqrt(dist / accel)
    return 2 * t_acc + (dist - accel * t_acc * t_acc) / vmax


def coupling(coil, phone, radius=DETECT_RADIUS):
    q = math.dist(coil, phone) / radius
    return math.exp(-q * q)


def serpentine(step=SCAN_STEP):
    pts, ltr = [], True
    y = 0.0
    while y <= TRAVEL_Y + 1e-9:
        xs = [min(x, TRAVEL_X) for x in frange(0, TRAVEL_X, step)] if ltr \
            else [max(x, 0.0) for x in frange(TRAVEL_X, 0, -step)]
        pts += [(x, min(y, TRAVEL_Y)) for x in xs]
        ltr = not ltr
        y += step
    return pts


def frange(start, stop, step):
    out, x = [], start
    while (x <= stop + 1e-9) if step > 0 else (x >= stop - 1e-9):
        out.append(round(x, 6))
        x += step
    return out


def spiral(centre, step, max_r):
    def clamp(p):
        return (min(max(p[0], 0), TRAVEL_X), min(max(p[1], 0), TRAVEL_Y))
    pts = [clamp(centre)]
    dirs = [(1, 0), (0, 1), (-1, 0), (0, -1)]
    p, leg, d = centre, 1, 0
    while leg * step <= max_r * 2:
        for _ in range(2):
            for _ in range(leg):
                p = (p[0] + dirs[d][0] * step, p[1] + dirs[d][1] * step)
                if math.dist(p, centre) <= max_r:
                    pts.append(clamp(p))
            d = (d + 1) % 4
        leg += 1
    return pts


def zone_plan(phone, rng, zone_noise=0.15):
    """Simulate capacitive zones: true zone scores ~0.9, neighbours leak,
    noise added; firmware then spirals hot zones hottest-first."""
    scores = []
    for r in range(ZONE_ROWS):
        for c in range(ZONE_COLS):
            centre = ((c + .5) * TRAVEL_X / ZONE_COLS,
                      (r + .5) * TRAVEL_Y / ZONE_ROWS)
            d = math.dist(centre, phone)
            base = math.exp(-(d / 55.0) ** 2)
            scores.append((base + rng.gauss(0, zone_noise), centre))
    hot = sorted([s for s in scores if s[0] >= 0.45], reverse=True)
    zw, zh = TRAVEL_X / ZONE_COLS, TRAVEL_Y / ZONE_ROWS
    zone_r = 0.75 * math.hypot(zw, zh)
    pts = []
    for _, centre in hot:
        pts += spiral(centre, SCAN_STEP, zone_r)
    return pts + serpentine()


def plan_for(strategy, phone, rng):
    if strategy == "camera":
        return []  # no scan plan: coordinates come from the camera
    if strategy == "serpentine":
        return serpentine()
    if strategy == "spiral":
        return spiral((TRAVEL_X / 2, TRAVEL_Y / 2), SCAN_STEP, 220)
    if strategy == "zone":
        return zone_plan(phone, rng)
    raise ValueError(strategy)


class Sim:
    def __init__(self, phone, strategy, rng, noise=0.03,
                 camera_sigma=CAMERA_SIGMA_MM):
        self.phone, self.rng, self.noise = phone, rng, noise
        self.camera_sigma = camera_sigma
        self.plan = plan_for(strategy, phone, rng)
        self.pos = (0.0, 0.0)
        self.time_s = 0.0
        self.probes = 0
        self.travel_mm = 0.0

    def move(self, p, speed=SCAN_SPEED):
        p = (min(max(p[0], 0), TRAVEL_X), min(max(p[1], 0), TRAVEL_Y))
        d = math.dist(self.pos, p)
        self.travel_mm += d
        self.time_s += move_time(d, speed)
        self.pos = p
        return p

    def probe_score(self):
        self.probes += 1
        self.time_s += PROBE_DWELL_S
        s = coupling(self.pos, self.phone)
        if self.noise:
            s += self.rng.gauss(0, self.noise)
        return max(0.0, min(1.0, s))

    def align(self, hit):
        samples = []
        for dy in frange(-FINE_RADIUS, FINE_RADIUS, FINE_STEP):
            for dx in frange(-FINE_RADIUS, FINE_RADIUS, FINE_STEP):
                p = self.move((hit[0] + dx, hit[1] + dy), FINE_SPEED)
                samples.append((p, self.probe_score()))
        sw = sum(s * s for _, s in samples if s >= 0.05)
        if sw <= 0:
            return None
        cx = sum(s * s * p[0] for p, s in samples if s >= 0.05) / sw
        cy = sum(s * s * p[1] for p, s in samples if s >= 0.05) / sw
        # Pattern-search hill climb (firmware align.h).
        best, best_s = (cx, cy), coupling((cx, cy), self.phone)
        self.move(best, FINE_SPEED)
        step = 10.0
        while step >= 1.5:
            improved = False
            for dx, dy in [(1,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1),(-1,1),(-1,-1)]:
                cand = self.move((best[0] + dx * step, best[1] + dy * step),
                                 FINE_SPEED)
                s = self.probe_score()
                if s > best_s + 1e-4:
                    best, best_s, improved = cand, s, True
                    break
            if not improved:
                step *= 0.5
        self.move(best, FINE_SPEED)
        return best

    def align_light(self, centre):
        """Camera-path alignment: 4x4 probes + centroid, no hill climb.
        Mirrors firmware lightAlignAndCharge / lightAlignPlan."""
        samples = []
        for dy in frange(-LIGHT_RADIUS, LIGHT_RADIUS, LIGHT_STEP):
            for dx in frange(-LIGHT_RADIUS, LIGHT_RADIUS, LIGHT_STEP):
                p = self.move((centre[0] + dx, centre[1] + dy), FINE_SPEED)
                samples.append((p, self.probe_score()))
        sw = sum(s * s for _, s in samples if s >= 0.05)
        if sw <= 0:
            return None
        cx = sum(s * s * p[0] for p, s in samples if s >= 0.05) / sw
        cy = sum(s * s * p[1] for p, s in samples if s >= 0.05) / sw
        return self.move((cx, cy), FINE_SPEED)

    def search_camera(self):
        """Camera + sensor hybrid, mirroring firmware tryCameraLocate:
        centre coordinates -> drive straight there -> Qi confirm ->
        light align. Wrong fix -> local spiral -> zone search."""
        self.time_s += CAMERA_LATENCY_S
        est = (self.phone[0] + self.rng.gauss(0, self.camera_sigma),
               self.phone[1] + self.rng.gauss(0, self.camera_sigma))
        est = self.move(est)
        if self.probe_score() >= 0.35:
            locked = self.align_light(est)
            if locked:
                return locked
        for p in spiral(est, SCAN_STEP, LOCAL_RADIUS):
            self.move(p)
            if self.probe_score() >= 0.35 and self.probe_score() >= 0.35:
                locked = self.align_light(p)
                if locked:
                    return locked
        self.plan = zone_plan(self.phone, self.rng)
        return self.search()

    def search(self):
        for p in self.plan:
            self.move(p)
            if self.probe_score() >= 0.35:
                # Firmware confirms with a second probe.
                if self.probe_score() < 0.35:
                    continue
                locked = self.align(p)
                if locked:
                    return locked
        return None


def run_trials(strategy, trials, seed, camera_sigma=CAMERA_SIGMA_MM):
    # Paired trials: every strategy faces the same phone positions.
    phone_rng = random.Random(seed)
    phones = [(phone_rng.uniform(0, TRAVEL_X), phone_rng.uniform(0, TRAVEL_Y))
              for _ in range(trials)]
    found, times, errors, probes = 0, [], [], []
    for i, phone in enumerate(phones):
        sim = Sim(phone, strategy, random.Random(seed * 100000 + i),
                  camera_sigma=camera_sigma)
        locked = sim.search_camera() if strategy == "camera" else sim.search()
        if locked:
            found += 1
            times.append(sim.time_s)
            errors.append(math.dist(locked, phone))
            probes.append(sim.probes)
    return found, times, errors, probes


def summarise(strategy, trials, seed, camera_sigma=CAMERA_SIGMA_MM):
    found, times, errors, probes = run_trials(strategy, trials, seed,
                                              camera_sigma)
    print(f"strategy        : {strategy}")
    print(f"found           : {found}/{trials}")
    if times:
        print(f"search time     : mean {statistics.mean(times):.1f} s, "
              f"median {statistics.median(times):.1f} s, "
              f"worst {max(times):.1f} s")
        print(f"align error     : mean {statistics.mean(errors):.1f} mm, "
              f"worst {max(errors):.1f} mm")
        print(f"probes          : mean {statistics.mean(probes):.0f}")
    return found == trials


def main(argv=None):
    global PROBE_DWELL_S
    p = argparse.ArgumentParser(description="DeskQi simulator v3 (camera + sensor)")
    p.add_argument("--phone-x", type=float, default=210.0)
    p.add_argument("--phone-y", type=float, default=130.0)
    p.add_argument("--strategy",
                   choices=["camera", "serpentine", "zone", "spiral"],
                   default="camera")
    p.add_argument("--camera-sigma", type=float, default=CAMERA_SIGMA_MM,
                   help="camera centre error per axis, mm (assumed)")
    p.add_argument("--dwell-s", type=float, default=PROBE_DWELL_S,
                   help="Qi probe dwell per point, seconds (assumed)")
    p.add_argument("--compare", action="store_true",
                   help="run all strategies on the same trial set")
    p.add_argument("--trials", type=int, default=1)
    p.add_argument("--seed", type=int, default=7)
    args = p.parse_args(argv)
    PROBE_DWELL_S = args.dwell_s

    if args.compare:
        ok = True
        for s in ["camera", "zone", "serpentine", "spiral"]:
            ok = summarise(s, max(args.trials, 100), args.seed,
                           args.camera_sigma) and ok
            print()
        return 0 if ok else 1
    if args.trials > 1:
        return 0 if summarise(args.strategy, args.trials, args.seed,
                              args.camera_sigma) else 1

    rng = random.Random(args.seed)
    sim = Sim((args.phone_x, args.phone_y), args.strategy, rng,
              camera_sigma=args.camera_sigma)
    locked = sim.search_camera() if args.strategy == "camera" else sim.search()
    print(f"phone at        : ({args.phone_x:.0f}, {args.phone_y:.0f}) mm")
    print(f"strategy        : {args.strategy}")
    if locked:
        print(f"locked at       : ({locked[0]:.1f}, {locked[1]:.1f}) mm")
        print(f"alignment error : {math.dist(locked, sim.phone):.1f} mm")
    else:
        print("locked at       : NOT FOUND")
    print(f"probes          : {sim.probes}")
    print(f"travel          : {sim.travel_mm:.0f} mm")
    print(f"estimated time  : {sim.time_s:.1f} s")
    return 0 if locked else 1


if __name__ == "__main__":
    sys.exit(main())
