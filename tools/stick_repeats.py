#!/usr/bin/env python3
"""Does the controller send old stick values twice, or were the sticks just slow? (Linux, read-only)

    python3 tools/stick_repeats.py --save run.json     # circle both sticks for 20 s
    python3 tools/stick_repeats.py --load run.json     # show a saved run again

Counts reports in which neither stick changed, grouped by how fast the sticks moved around that
moment. A slow stick repeats 8-bit values by itself. A fast one does not, so repeats there are old data.
"""
import argparse
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import measure

BINS = (0, 1, 2, 4, 8, 16, 1e9)     # stick movement in 8-bit steps per report
FAST = 4


def analyse(rows: list[list[float]]) -> dict:
    """rows: [t_ms, lx, ly, rx, ry]"""
    bins = [[0, 0] for _ in BINS[1:]]
    speeds, after, runs, run = [], [], {}, 0
    for i in range(4, len(rows) - 4):
        p = [r[1:] for r in rows[i - 4:i + 5]]
        # Each stick on its own: net movement over 8 reports, so one repeat hardly changes it
        speed = max(math.dist(p[0][k:k + 2], p[8][k:k + 2]) for k in (0, 2)) / 8
        same = p[3] == p[4]
        b = next(n for n, hi in enumerate(BINS[1:]) if speed < hi)
        bins[b][0] += 1
        bins[b][1] += same
        speeds.append(speed)
        if speed >= FAST and same:
            run += 1
            if p[5] != p[4]:
                after.append(max(math.dist(p[4][k:k + 2], p[5][k:k + 2]) for k in (0, 2)) / speed)
        elif run:
            runs[run] = runs.get(run, 0) + 1
            run = 0
    fast = [sum(b[j] for b, lo in zip(bins, BINS) if lo >= FAST) for j in (0, 1)]
    return {"bins": bins, "fast": fast, "runs": runs,
            "speed": sorted(speeds)[len(speeds) // 2],
            "after": sorted(after)[len(after) // 2] if after else 0.0}


def show(rows: list[list[float]]) -> None:
    r = analyse(rows)
    print(f"\n{len(rows)} reports, {(len(rows) - 1) / (rows[-1][0] - rows[0][0]) * 1000:.0f} per second,"
          f" typical stick speed {r['speed']:.1f} steps per report")
    print(f"  {'speed (steps/report)':<22}{'reports':>9}{'repeated':>10}")
    for (n, same), lo, hi in zip(r["bins"], BINS, BINS[1:]):
        if n:
            print(f"  {f'{lo} to {hi}' if hi < 1e9 else f'{lo} and up':<22}{n:>9}{same / n:>10.1%}")
    n, same = r["fast"]
    if n < 1000:
        print(f"  Only {n} reports with fast sticks: circle faster and run it again.")
    else:
        print(f"  Repeated while moving fast: {same / n:.1%}. Repeats in a row: {dict(sorted(r['runs'].items()))}")
        print(f"  Step after a repeat: {r['after']:.1f}x a normal step (about 2 = one old value was sent)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--path")
    ap.add_argument("--move", type=float, default=20)
    ap.add_argument("--save", type=Path)
    ap.add_argument("--load", type=Path)
    a = ap.parse_args()
    if a.load:
        return show(json.loads(a.load.read_text()))
    if a.save and a.save.exists():
        ap.error(f"{a.save} already exists")
    dev = measure.pick_device(a.path)
    if dev.parse is None:
        sys.exit("XInput has no raw reports on Linux, use D-Input.")
    print(f"Found {dev.mode}: {dev.name} ({dev.path})")
    measure.countdown("Circle BOTH sticks quickly along the edge, starting NOW, until this stops.")
    samples, _ = measure.capture(dev, a.move)
    rows = [[s.t, *s.axes[:4]] for s in samples]
    if a.save:
        a.save.write_text(json.dumps(rows))
    show(rows)
    if a.save:
        print(f"Saved to {a.save}")


if __name__ == "__main__":
    main()
