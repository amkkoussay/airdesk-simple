#!/usr/bin/env python3
"""AirDesk search-algorithm simulator.

Models the firmware's strategy on the 400x300 mm prototype area:
serpentine coarse scan (30 mm grid), Qi receiver detection within a
coupling radius, then fine-tune over a small grid and settle on the
centre of the detecting region.

This simulates the *algorithm*, not electromagnetics. Detection radius
is an assumption to replace with bench measurements.

Usage:
    python3 simulate.py
    python3 simulate.py --phone-x 312 --phone-y 148
    python3 simulate.py --random --seed 7
    python3 simulate.py --scan-step 20 --detect-radius 25
"""

import argparse
import math
import random
import sys

# Geometry mirrors firmware/airdesk/airdesk.ino
TRAVEL_X_MM = 340.0
TRAVEL_Y_MM = 240.0
SCAN_STEP_MM = 30.0
FINE_STEP_MM = 10.0       # firmware probes every FINE_STEP*2 in fine grid
FINE_RADIUS_MM = 30.0
DETECT_RADIUS_MM = 28.0   # assumption: receiver answers within this range
PROBE_DWELL_S = 0.15
TRAVEL_SPEED_MM_S = 120.0


def frange(start, stop, step):
    """Inclusive float range that tolerates direction."""
    values = []
    x = start
    if step > 0:
        while x <= stop + 1e-9:
            values.append(round(x, 6))
            x += step
    else:
        while x >= stop - 1e-9:
            values.append(round(x, 6))
            x += step
    return values


class Sim:
    def __init__(self, phone_x, phone_y, scan_step, detect_radius):
        self.phone = (phone_x, phone_y)
        self.scan_step = scan_step
        self.detect_radius = detect_radius
        self.pos = (0.0, 0.0)
        self.travel_mm = 0.0
        self.probes = 0

    def move_to(self, x, y):
        x = min(max(x, 0.0), TRAVEL_X_MM)
        y = min(max(y, 0.0), TRAVEL_Y_MM)
        self.travel_mm += math.dist(self.pos, (x, y))
        self.pos = (x, y)
        return x, y

    def probe(self):
        self.probes += 1
        return math.dist(self.pos, self.phone) <= self.detect_radius

    def fine_tune(self, hit_x, hit_y):
        hits = []
        for dy in frange(-FINE_RADIUS_MM, FINE_RADIUS_MM, FINE_STEP_MM):
            for dx in frange(-FINE_RADIUS_MM, FINE_RADIUS_MM, FINE_STEP_MM):
                x, y = self.move_to(hit_x + dx, hit_y + dy)
                if self.probe():
                    hits.append((x, y))
        if not hits:
            return None
        cx = sum(h[0] for h in hits) / len(hits)
        cy = sum(h[1] for h in hits) / len(hits)
        self.move_to(cx, cy)
        return cx, cy

    def search(self):
        left_to_right = True
        for y in frange(0, TRAVEL_Y_MM, self.scan_step):
            xs = frange(0, TRAVEL_X_MM, self.scan_step) if left_to_right \
                else frange(TRAVEL_X_MM, 0, -self.scan_step)
            for x in xs:
                self.move_to(x, y)
                if self.probe():
                    locked = self.fine_tune(x, y)
                    if locked:
                        return locked
            left_to_right = not left_to_right
        return None

    def report(self, locked):
        travel_s = self.travel_mm / TRAVEL_SPEED_MM_S
        probe_s = self.probes * PROBE_DWELL_S
        print(f"phone at        : ({self.phone[0]:.0f}, {self.phone[1]:.0f}) mm")
        if locked:
            err = math.dist(locked, self.phone)
            print(f"locked at       : ({locked[0]:.1f}, {locked[1]:.1f}) mm")
            print(f"alignment error : {err:.1f} mm")
        else:
            print("locked at       : NOT FOUND")
        print(f"probes          : {self.probes}")
        print(f"travel          : {self.travel_mm:.0f} mm")
        print(f"estimated time  : {travel_s + probe_s:.1f} s "
              f"(travel {travel_s:.1f} s + probing {probe_s:.1f} s)")
        return locked is not None


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--phone-x", type=float, default=210.0)
    p.add_argument("--phone-y", type=float, default=130.0)
    p.add_argument("--random", action="store_true", help="random phone position")
    p.add_argument("--seed", type=int, default=None)
    p.add_argument("--scan-step", type=float, default=SCAN_STEP_MM)
    p.add_argument("--detect-radius", type=float, default=DETECT_RADIUS_MM)
    p.add_argument("--trials", type=int, default=1,
                   help="run N random trials and summarise (implies --random)")
    args = p.parse_args(argv)

    rng = random.Random(args.seed)

    if args.trials > 1:
        found = 0
        times, errors = [], []
        for _ in range(args.trials):
            sim = Sim(rng.uniform(0, TRAVEL_X_MM), rng.uniform(0, TRAVEL_Y_MM),
                      args.scan_step, args.detect_radius)
            locked = sim.search()
            if locked:
                found += 1
                times.append(sim.travel_mm / TRAVEL_SPEED_MM_S
                             + sim.probes * PROBE_DWELL_S)
                errors.append(math.dist(locked, sim.phone))
        print(f"trials          : {args.trials}")
        print(f"found           : {found}/{args.trials}")
        if times:
            print(f"mean search time: {sum(times)/len(times):.1f} s "
                  f"(worst {max(times):.1f} s)")
            print(f"mean align error: {sum(errors)/len(errors):.1f} mm "
                  f"(worst {max(errors):.1f} mm)")
        return 0 if found == args.trials else 1

    if args.random:
        args.phone_x = rng.uniform(0, TRAVEL_X_MM)
        args.phone_y = rng.uniform(0, TRAVEL_Y_MM)

    sim = Sim(args.phone_x, args.phone_y, args.scan_step, args.detect_radius)
    locked = sim.search()
    ok = sim.report(locked)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
