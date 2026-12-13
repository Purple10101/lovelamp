"""Capture both lamps' serial CSV at once and summarise proximity for one position.

Usage (PlatformIO's Python has pyserial):
    ~/.platformio/penv/Scripts/python.exe tools/rssi_capture.py LABEL SECONDS PORT[=name] PORT[=name]
    e.g. tools/rssi_capture.py touching 20 COM13=mine COM14=hers

Raw logs go to logs/<timestamp>_<label>_<name>.csv (git-ignored). The summary
shows, per lamp: how it hears the peer (my_rssi), the combined/smoothed value
both lamps agree on, closeness, zones seen, packet rate, jolts and mutual bumps.
"""

import os
import statistics as st
import sys
import threading
import time
from collections import Counter
from datetime import datetime

import serial

BAUD = 921600  # must match SERIAL_BAUD in platformio.ini
HEADER = "t_ms,my_rssi,peer_rssi,combined,smoothed,closeness,zone,pkt_s"


def capture(port, seconds, out):
    s = serial.Serial()
    s.port, s.baudrate, s.timeout = port, BAUD, 0.1
    s.dtr = s.rts = False  # don't reset the board on open
    s.open()
    buf, end = b"", time.time() + seconds
    while time.time() < end:
        buf += s.read(4096)
    s.close()
    out[port] = buf.decode("utf-8", "replace").splitlines()


def summarise(name, lines):
    rows, events = [], []
    for ln in lines:
        ln = ln.strip()
        if ln.startswith("#"):
            events.append(ln)
            continue
        p = ln.split(",")
        if len(p) != 8 or not p[0].isdigit():
            continue
        try:
            rows.append(dict(my=int(p[1]), peer=int(p[2]), comb=float(p[3]), smooth=float(p[4]),
                             close=float(p[5]), zone=p[6], pkt=float(p[7])))
        except ValueError:
            pass

    print(f"\n[{name}] {len(rows)} samples")
    if not rows:
        print("  no CSV rows (is the lamp firmware running?)")
        return
    heard = [r["my"] for r in rows if r["my"] > -128]
    comb = [r["comb"] for r in rows if r["comb"] == r["comb"]]  # drop NaN

    def stats(label, v):
        if not v:
            print(f"  {label:<22} none")
            return
        sd = st.pstdev(v) if len(v) > 1 else 0.0
        print(f"  {label:<22} median {st.median(v):6.1f}  min {min(v):6.1f}  max {max(v):6.1f}  sd {sd:4.1f}")

    stats("how I hear peer (dBm)", heard)
    stats("combined (dBm)", comb)
    stats("smoothed (dBm)", [r["smooth"] for r in rows])
    stats("closeness 0..1", [r["close"] for r in rows])
    print(f"  {'packets/s':<22} median {st.median(r['pkt'] for r in rows):.1f}")
    zones = Counter(r["zone"] for r in rows)
    print("  zones                  " + "  ".join(f"{z} {100 * n / len(rows):.0f}%" for z, n in zones.most_common()))
    jolts = [e for e in events if e.startswith("# jolt")]
    bumps = [e for e in events if "local bump" in e]
    mutual = [e for e in events if "MUTUAL" in e]
    print(f"  jolts logged {len(jolts)}  local bumps {len(bumps)}  MUTUAL bumps {len(mutual)}")
    for e in jolts:
        print("    " + e)


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        sys.exit(1)
    label, seconds = sys.argv[1], float(sys.argv[2])
    ports = [(a.split("=") + [a])[:2] for a in sys.argv[3:]]

    out = {}
    threads = [threading.Thread(target=capture, args=(p, seconds, out)) for p, _ in ports]
    for t in threads:
        t.start()
    for t in threads:
        t.join()

    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "logs")
    os.makedirs(root, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    print(f"=== {label} ({seconds:.0f} s) ===")
    for port, name in ports:
        lines = out.get(port, [])
        with open(os.path.join(root, f"{stamp}_{label}_{name}.csv"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines))
        summarise(name, lines)


if __name__ == "__main__":
    main()
