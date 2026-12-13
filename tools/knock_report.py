"""Summarises the knocks in a Lampview log: does the direction of a jolt tell
a lamp-on-lamp knock from lifting, setting down or a bang on the table?

Usage:
    python tools/knock_report.py [logs/lampview-....jsonl] [--trace]

Needs firmware that sends "knock" events (per-axis measurement, 2026-12-13).
Label the test cases with Lampview's position marks ("knock", "lift",
"set down", "table bang", ...): each knock is filed under the latest mark.

Orientation (IDEAS.md D-11): seen from the front, hers is on the left and mine
on the right, and they meet on their Core2's +X (speaker) side. Hers' stack is
upright; mine's is turned 180 degrees (DISPLAY_ROTATION=2, IMU y = -1 g at rest).
So a knock at the seam pushes each lamp away from the seam: -X in each lamp's
own frame (the "seam" column, + = away), which is left for hers and right for
mine as seen from the front. A real lamp-on-lamp knock should show seam > 0 on
both lamps and pair cos near -1.

Vectors are printed as seen from the front of each lamp: R is to the right, U is
up and O is out of the screen towards you (mine's IMU x and y are negated). U is
confirmed by gravity on both lamps; R and O assume the IMU's x is the stack's X
(M5Unified's frame) and should be confirmed with a knock from a known side.

Columns:
  g      size of the knock, per axis, gravity removed (g)
  old    the trigger's own measure, | |a| - baseline | (g); "B" = it fired
  seam   the peak push away from the seam (g); share = its part of the push
  side   horizontal share of the peak push (100% = all sideways)
  first  horizontal share of the first sample over the threshold
  up     the peak push along "up" (g, + = upwards)
  peak   the peak push, R/U/O (g)
  Hz     IMU samples per second during the knock
  pair   the other lamp knocked within 150 ms; cos = how the two peak pushes
         line up (-1 = opposite, as two lamps pushed apart by one knock)
"""
import glob
import json
import math
import os
import sys
from collections import defaultdict

PAIR_MS = 150
ROTATION = {"mine": 2, "hers": 0}


def to_screen(lamp, v):
    x, y, z = v
    if ROTATION.get(lamp, 0) == 2:
        return (-x, -y, z)
    return (x, y, z)


def cos(a, b):
    la = math.sqrt(sum(c * c for c in a))
    lb = math.sqrt(sum(c * c for c in b))
    if la < 1e-6 or lb < 1e-6:
        return float("nan")
    return sum(p * q for p, q in zip(a, b)) / (la * lb)


def median(xs):
    xs = sorted(xs)
    if not xs:
        return float("nan")
    n = len(xs)
    return xs[n // 2] if n % 2 else (xs[n // 2 - 1] + xs[n // 2]) / 2


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    trace = "--trace" in sys.argv
    if args:
        path = args[0]
    else:
        logs = sorted(glob.glob(os.path.join(os.path.dirname(__file__), "..", "logs", "lampview-*.jsonl")),
                      key=os.path.getmtime)
        if not logs:
            sys.exit("no logs found")
        path = logs[-1]

    knocks, marks = [], []
    with open(path, encoding="utf-8") as f:
        for line in f:
            try:
                d = json.loads(line)
            except ValueError:
                continue
            if "mark" in d:
                marks.append(d)
            elif d.get("ev") == "knock":
                # Host time of the onset: the event is sent when the knock ends.
                d["on"] = d["_rx"] - (d["t"] - d["at"])
                knocks.append(d)
    if not knocks:
        sys.exit(f"{path}: no knock events (needs the knock-measurement firmware)")
    knocks.sort(key=lambda k: k["on"])
    marks.sort(key=lambda m: m["_rx"])
    t0 = min([k["on"] for k in knocks] + [m["_rx"] for m in marks])

    def mark_at(ms):
        label = "(none)"
        for m in marks:
            if m["_rx"] <= ms:
                label = m["mark"]
        return label

    for k in knocks:
        k["label"] = mark_at(k["on"])
        # Older events have no seam fields: the seam is +X in each lamp's own frame.
        k.setdefault("seam", -k["peak"][0])
        k.setdefault("sshare", abs(k["peak"][0]) / k["g"] if k["g"] > 0 else 0.0)
        k["scr"] = to_screen(k["id"], k["peak"])
        k["pair"] = None
    for k in knocks:
        best = None
        for o in knocks:
            if o["id"] != k["id"] and abs(o["on"] - k["on"]) <= PAIR_MS:
                if best is None or abs(o["on"] - k["on"]) < abs(best["on"] - k["on"]):
                    best = o
        k["pair"] = best

    print(f"Log: {path}")
    print(f"{len(knocks)} knocks, {len(marks)} marks\n")
    print("    t(s)  lamp  mark          g     old    seam  share  side first  up     peak R/U/O            Hz   pair")
    for k in knocks:
        hz = (k["n"] - 1) * 1000.0 / k["dur"] if k["dur"] > 0 and k["n"] > 1 else float("nan")
        pair = ""
        if k["pair"]:
            pair = f"{k['pair']['id']} cos {cos(k['scr'], k['pair']['scr']):+.2f}"
        r, u, o = k["scr"]
        print(f"{(k['on'] - t0) / 1000:8.1f}  {k['id']:4s}  {k['label'][:12]:12s} {k['g']:5.2f}  "
              f"{k['mg']:5.2f}{'B' if k['bump'] else ' '}  {k['seam']:+5.2f}  {k['sshare'] * 100:4.0f}%  "
              f"{k['side'] * 100:4.0f}% {k['fside'] * 100:4.0f}%  "
              f"{k['up']:+5.2f}  ({r:+5.2f} {u:+5.2f} {o:+5.2f})  {hz:5.0f}  {pair}")
        if trace:
            for s in k.get("tr", []):
                sr, su, so = to_screen(k["id"], s)
                print(f"{'':42s}trace ({sr:+5.2f} {su:+5.2f} {so:+5.2f})")

    print("\n== By mark ==")
    print("mark          lamp  n   bumps  seam(med) share(med) side(med) first(med)  |up|(med)  paired  cos(med)")
    groups = defaultdict(list)
    for k in knocks:
        groups[(k["label"], k["id"])].append(k)
    for (label, lid), ks in sorted(groups.items()):
        cs = [cos(k["scr"], k["pair"]["scr"]) for k in ks if k["pair"]]
        row = (f"{label[:12]:12s}  {lid:4s}  {len(ks):<3d} {sum(1 for k in ks if k['bump']):<6d} "
               f"{median([k['seam'] for k in ks]):+7.2f}   {median([k['sshare'] for k in ks]) * 100:6.0f}%    "
               f"{median([k['side'] for k in ks]) * 100:6.0f}%   {median([k['fside'] for k in ks]) * 100:6.0f}%    "
               f"{median([abs(k['up']) for k in ks]):6.2f}     {len(cs):<6d}")
        if cs:
            row += f"  {median(cs):+.2f}"
        print(row)


if __name__ == "__main__":
    main()
