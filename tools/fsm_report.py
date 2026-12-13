"""Summarises a Lampview log for tuning the proximity state machine.

Usage:
    python tools/fsm_report.py [logs/lampview-....jsonl]   (default: the newest log)

Prints:
  1. every state transition, with its rule (T1..T13), the signal strength,
     the partner's state, and the position mark in force at the time;
  2. how long each lamp spent in each state;
  3. periods where the two lamps disagreed about the state for over 1 s;
  4. every jolt above the bump threshold, and whether the other lamp jolted
     within the mutual-knock window (that is what a TOUCH needs).

Times are seconds from the start of the log.
"""
import glob
import json
import os
import sys
from collections import defaultdict

STATES = {0: "UNKNOWN", 1: "ALONE", 2: "NEAR1", 3: "NEAR2", 4: "TOUCH", 5: "MERGE"}
MATCH_MS = 500  # cfg::kBumpMatchWindowMs


def load(path):
    rows, events, marks = [], [], []
    with open(path, encoding="utf-8") as f:
        for line in f:
            try:
                d = json.loads(line)
            except ValueError:
                continue
            if "mark" in d:
                marks.append(d)
            elif "ev" in d:
                events.append(d)
            elif "st" in d or "zone" in d:
                rows.append(d)
    return rows, events, marks


def main():
    if len(sys.argv) > 1:
        path = sys.argv[1]
    else:
        logs = sorted(glob.glob(os.path.join(os.path.dirname(__file__), "..", "logs", "lampview-*.jsonl")),
                      key=os.path.getmtime)
        if not logs:
            sys.exit("no logs found")
        path = logs[-1]
    rows, events, marks = load(path)
    if not rows:
        sys.exit(f"{path}: no telemetry")
    t0 = min(r["_rx"] for r in rows)
    sec = lambda ms: (ms - t0) / 1000.0
    marks.sort(key=lambda m: m["_rx"])

    def mark_at(ms):
        label = ""
        for m in marks:
            if m["_rx"] <= ms:
                label = m["mark"]
        return label

    print(f"Log: {path}")
    print(f"Span: {sec(max(r['_rx'] for r in rows)):.0f} s, "
          f"{len(rows)} telemetry rows, {len(events)} events, {len(marks)} marks")
    if not any("st" in r for r in rows):
        print("No state-machine fields: this log is from firmware before the FSM.")
        return

    # 1. Transitions
    print("\n== Transitions ==")
    print("    t(s)  lamp  from   -> to      rule  rssi    partner  mark")
    fsm = [e for e in events if e["ev"] == "fsm"]
    for e in fsm:
        rssi = "" if e.get("rssi") is None else f"{e['rssi']:6.1f}"
        print(f"{sec(e['_rx']):8.1f}  {e['id']:4s}  {STATES.get(e['from'], '?'):6s} -> {STATES.get(e['to'], '?'):6s}  "
              f"T{e['tid']:<3d} {rssi:6s}  {STATES.get(e.get('pst', 0), '?'):7s}  {mark_at(e['_rx'])}")
    if not fsm:
        print("  (none: transitions before the viewer started aren't logged)")

    # 2. Time in each state, from telemetry
    print("\n== Time in each state ==")
    by_id = defaultdict(list)
    for r in rows:
        if "st" in r:
            by_id[r["id"]].append(r)
    for lid, rr in sorted(by_id.items()):
        dur = defaultdict(float)
        for a, b in zip(rr, rr[1:]):
            gap = b["_rx"] - a["_rx"]
            if gap < 2000:
                dur[a["st"]] += gap / 1000.0
        parts = ", ".join(f"{STATES[s]} {d:.0f} s" for s, d in sorted(dur.items()))
        print(f"  {lid}: {parts}")

    # 3. Disagreements: sample both lamps every 100 ms
    print("\n== Disagreements longer than 1 s ==")
    if len(by_id) < 2:
        print("  (only one lamp in the log)")
    else:
        ids = sorted(by_id)
        def state_at(rr, ms):
            cur = None
            for r in rr:
                if r["_rx"] > ms:
                    break
                cur = r
            return cur["st"] if cur and ms - cur["_rx"] < 1500 else None
        start = max(by_id[i][0]["_rx"] for i in ids)
        end = min(by_id[i][-1]["_rx"] for i in ids)
        found, run_from, run_states = 0, None, None
        ms = start
        while ms <= end + 100:
            a, b = state_at(by_id[ids[0]], ms), state_at(by_id[ids[1]], ms)
            differ = a is not None and b is not None and a != b and ms <= end
            if differ and run_from is None:
                run_from, run_states = ms, (a, b)
            elif not differ and run_from is not None:
                if ms - run_from > 1000:
                    found += 1
                    print(f"  {sec(run_from):7.1f}-{sec(ms):7.1f} s: {ids[0]} {STATES[run_states[0]]}, "
                          f"{ids[1]} {STATES[run_states[1]]}  ({mark_at(run_from)})")
                run_from = None
            ms += 100
        if not found:
            print("  none")

    # 4. Jolts: which had a partner jolt within the match window?
    print("\n== Bumps (jolts over the threshold) ==")
    bumps = sorted((e for e in events if e["ev"] == "bump"), key=lambda e: e["_rx"])
    # Event arrival times include serial/USB latency on both sides; use a
    # slightly wider window than the firmware's, and say so.
    win = MATCH_MS + 150
    paired = set()
    print(f"  pairs = both lamps bumped within {win} ms of each other (arrival times)")
    if not bumps:
        print("  none")
    for i, e in enumerate(bumps):
        if i in paired:
            continue
        partner = None
        for j in range(i + 1, len(bumps)):
            o = bumps[j]
            if o["_rx"] - e["_rx"] > win:
                break
            if o["id"] != e["id"] and j not in paired:
                partner = j
                break
        rssi = None
        for r in by_id.get(e["id"], []):
            if r["_rx"] <= e["_rx"]:
                rssi = r.get("smooth")
        rs = f"{rssi:6.1f} dBm" if rssi is not None else ""
        if partner is not None:
            paired.update((i, partner))
            o = bumps[partner]
            print(f"  {sec(e['_rx']):7.1f} s  PAIR    {e['id']} {e.get('g', 0):.2f} g + {o['id']} {o.get('g', 0):.2f} g, "
                  f"{o['_rx'] - e['_rx']} ms apart, {rs}  {mark_at(e['_rx'])}")
        else:
            print(f"  {sec(e['_rx']):7.1f} s  single  {e['id']} {e.get('g', 0):.2f} g, {rs}  {mark_at(e['_rx'])}")
    touches = sum(1 for e in fsm if e["to"] == 4)
    print(f"\n  {len(paired) // 2} paired bumps, {len(bumps) - len(paired)} single; "
          f"{touches} entries into TOUCH (counting both lamps)")


if __name__ == "__main__":
    main()
