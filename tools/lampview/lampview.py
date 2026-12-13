"""Lampview: a live dashboard for both lamps, served on localhost.

Receives telemetry from the lamps two ways and merges them per lamp:
  - Wi-Fi: UDP datagrams on port 47800 (needs WIFI_SSID in include/secrets.h)
  - USB:   '@'-prefixed JSON lines on any connected Core2 serial port

Run with PlatformIO's Python (it already has pyserial):
    ~/.platformio/penv/Scripts/python.exe tools/lampview/lampview.py

Options:
    --port N          web UI port (default: first free port from 8787)
    --udp N           UDP telemetry port (default 47800; 0 disables)
    --serial LIST     'auto' (default), 'none', or ports like COM13,COM14
    --no-browser      don't open the browser

Everything received is also written to logs/lampview-<time>.jsonl. Position
marks typed in the UI are written there too, so a test session can be
analysed later.
"""

import argparse
import json
import os
import queue
import socket
import struct
import sys
import threading
import time
import webbrowser
import zlib
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

try:
    import serial
    import serial.tools.list_ports
except ImportError:  # USB transport is optional
    serial = None

HERE = os.path.dirname(os.path.abspath(__file__))
LOG_DIR = os.path.normpath(os.path.join(HERE, "..", "..", "logs"))
BAUD = 921600  # must match SERIAL_BAUD in platformio.ini
CORE2_USB = {(0x1A86, 0x55D4)}  # CH9102 on the Core2 v1.x


def now_ms():
    return int(time.time() * 1000)


def png_rgb(w, h, rgb):
    """Encodes raw 8-bit RGB pixels as a PNG (stdlib only)."""
    raw = b"".join(b"\x00" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(kind, data):
        c = kind + data
        return struct.pack(">I", len(data)) + c + struct.pack(">I", zlib.crc32(c) & 0xFFFFFFFF)

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


class Hub:
    """Merges messages from all transports, de-duplicates, logs, and fans out."""

    def __init__(self):
        self.lock = threading.Lock()
        self.clients = []  # one queue per browser
        self.latest = {}  # lamp id -> last telemetry (non-event) message
        self.cfg = {}  # lamp id -> latest tuning constants
        self.recent = {}  # lamp id -> deque of recent 'n' values (de-dup)
        self.links = {}  # lamp id -> {"usb": {...}, "wifi": {...}}
        self.ports = {}  # serial port name -> open Serial (for sending commands)
        self.shots = {}  # lamp id -> (time ms, PNG bytes) of the real screen
        os.makedirs(LOG_DIR, exist_ok=True)
        self.log_path = os.path.join(LOG_DIR, f"lampview-{datetime.now():%Y%m%d-%H%M%S}.jsonl")
        self.log = open(self.log_path, "a", encoding="utf-8")

    def ingest(self, msg, src, where):
        lid = msg.get("id")
        if not lid:
            return
        rx = now_ms()
        with self.lock:
            link = self.links.setdefault(lid, {}).setdefault(src, {})
            link.update(last=rx, where=where)
            link["count"] = link.get("count", 0) + 1

            # The same message can arrive over both USB and Wi-Fi.
            seen = self.recent.setdefault(lid, deque(maxlen=200))
            n = msg.get("n")
            if msg.get("ev") == "boot":
                seen.clear()  # counter restarts after a reboot
            if n is not None and n in seen:
                return
            seen.append(n)

            msg["_rx"], msg["_src"] = rx, src
            if "cFar" in msg:
                self.cfg[lid] = {k: v for k, v in msg.items()
                                 if (k[0] == "c" and k[1:2].isupper()) or k in ("dispW", "dispH", "rot")}
            if "ev" not in msg:
                self.latest[lid] = msg
            self.log.write(json.dumps(msg, separators=(",", ":")) + "\n")
        self.broadcast({"type": "msg", "msg": msg})

    def log_line(self, lid, text, src):
        msg = {"id": lid, "ev": "log", "text": text, "_rx": now_ms(), "_src": src}
        with self.lock:
            self.log.write(json.dumps(msg) + "\n")
        self.broadcast({"type": "msg", "msg": msg})

    def mark(self, label):
        msg = {"mark": label, "_rx": now_ms()}
        with self.lock:
            self.log.write(json.dumps(msg) + "\n")
            self.log.flush()
        self.broadcast({"type": "mark", "msg": msg})

    def request_shot(self, lid):
        """Asks a lamp for its real screen over USB. Returns an error string or None."""
        with self.lock:
            usb = self.links.get(lid, {}).get("usb")
        port = usb and usb.get("where")
        s = self.ports.get(port) if port else None
        if not s:
            return f"{lid} is not connected over USB"
        try:
            s.write(b"S")
        except (OSError, serial.SerialException) as e:
            return f"could not write to {port}: {e}"
        return None

    def set_shot(self, lid, png):
        t = now_ms()
        with self.lock:
            self.shots[lid] = (t, png)
        self.broadcast({"type": "shot", "id": lid, "t": t})

    def links_snapshot(self):
        with self.lock:
            return json.loads(json.dumps(self.links))

    def snapshot(self):
        with self.lock:
            return {"latest": dict(self.latest), "cfg": dict(self.cfg), "log": self.log_path}

    def broadcast(self, item):
        data = json.dumps(item, separators=(",", ":"))
        with self.lock:
            for q in list(self.clients):
                try:
                    q.put_nowait(data)
                except queue.Full:
                    pass  # a stalled browser tab just misses messages

    def subscribe(self):
        q = queue.Queue(maxsize=2000)
        with self.lock:
            self.clients.append(q)
        return q

    def unsubscribe(self, q):
        with self.lock:
            if q in self.clients:
                self.clients.remove(q)


# ---------------------------------------------------------------------------
# Transports
# ---------------------------------------------------------------------------

def udp_loop(hub, port):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        s.bind(("0.0.0.0", port))
    except OSError as e:
        print(f"! UDP port {port} unavailable ({e}); Wi-Fi telemetry disabled")
        return
    print(f"  Wi-Fi: listening for UDP telemetry on port {port}")
    while True:
        data, addr = s.recvfrom(4096)
        try:
            msg = json.loads(data.decode("utf-8"))
        except ValueError:
            continue
        hub.ingest(msg, "wifi", addr[0])


def serial_loop(hub, port):
    """Reads one serial port forever, reconnecting when it disappears or is busy."""
    lid = None
    warned = False
    while True:
        try:
            s = serial.Serial()
            s.port, s.baudrate, s.timeout = port, BAUD, 0.5
            s.dtr = s.rts = False  # opening must not reset the lamp
            s.open()
            print(f"  USB: reading {port}")
            warned = False
            hub.ports[port] = s
            buf = b""
            shot = None  # (w, h, bytes still expected) while a screenshot is arriving
            while True:
                buf += s.read(65536 if shot else 4096)
                while True:
                    if shot:
                        w, h, need = shot
                        if len(buf) < need:
                            break
                        pixels, buf = buf[:need], buf[need:]
                        shot = None
                        if lid:
                            hub.set_shot(lid, png_rgb(w, h, pixels))
                        continue
                    nl = buf.find(b"\n")
                    if nl < 0:
                        break
                    line = buf[:nl].decode("utf-8", "replace").strip()
                    buf = buf[nl + 1:]
                    if line.startswith("@{"):
                        try:
                            msg = json.loads(line[1:])
                        except ValueError:
                            continue
                        lid = msg.get("id", lid)
                        hub.ingest(msg, "usb", port)
                    elif line.startswith("SHOT "):
                        try:
                            w, h, n = (int(v) for v in line.split()[1:4])
                            shot = (w, h, n)
                        except ValueError:
                            pass
                    elif line.startswith("#") and lid:
                        hub.log_line(lid, line[1:].strip(), "usb")
        except (OSError, serial.SerialException) as e:
            hub.ports.pop(port, None)
            if not warned:
                print(f"  USB: {port} unavailable ({e.__class__.__name__}); retrying in the background")
                warned = True
            time.sleep(2)


def find_core2_ports():
    return [p.device for p in serial.tools.list_ports.comports() if (p.vid, p.pid) in CORE2_USB]


def serial_watch(hub, fixed):
    """Starts a reader per Core2 port, including ones plugged in later."""
    started = set()
    while True:
        for port in fixed or find_core2_ports():
            if port not in started:
                started.add(port)
                threading.Thread(target=serial_loop, args=(hub, port), daemon=True).start()
        time.sleep(3)


# ---------------------------------------------------------------------------
# Web server
# ---------------------------------------------------------------------------

def make_handler(hub):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def send_body(self, code, ctype, body):
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            if self.path in ("/", "/index.html"):
                with open(os.path.join(HERE, "index.html"), "rb") as f:
                    self.send_body(200, "text/html; charset=utf-8", f.read())
            elif self.path == "/state":
                body = dict(hub.snapshot(), links=hub.links_snapshot(), now=now_ms())
                self.send_body(200, "application/json", json.dumps(body).encode())
            elif self.path == "/events":
                self.stream()
            elif self.path.startswith("/shot/"):
                lid = self.path[len("/shot/"):].split(".")[0].split("?")[0]
                shot = hub.shots.get(lid)
                if shot:
                    self.send_body(200, "image/png", shot[1])
                else:
                    self.send_body(404, "text/plain", b"no screenshot yet")
            else:
                self.send_body(404, "text/plain", b"not found")

        def do_POST(self):
            if self.path == "/mark":
                n = int(self.headers.get("Content-Length", 0))
                label = json.loads(self.rfile.read(n) or b"{}").get("label", "").strip()[:80]
                if label:
                    hub.mark(label)
                self.send_body(200, "application/json", b"{}")
            elif self.path == "/shot":
                n = int(self.headers.get("Content-Length", 0))
                lid = json.loads(self.rfile.read(n) or b"{}").get("id", "")
                err = hub.request_shot(lid)
                self.send_body(200 if not err else 409, "application/json", json.dumps({"error": err}).encode())
            else:
                self.send_body(404, "text/plain", b"not found")

        def stream(self):
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            q = hub.subscribe()
            try:
                last_links = 0
                while True:
                    try:
                        data = q.get(timeout=0.5)
                        self.wfile.write(f"data: {data}\n\n".encode())
                    except queue.Empty:
                        pass
                    if time.time() - last_links >= 0.5:
                        last_links = time.time()
                        links = json.dumps({"type": "links", "links": hub.links_snapshot(), "now": now_ms()})
                        self.wfile.write(f"data: {links}\n\n".encode())
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass
            finally:
                hub.unsubscribe(q)

    return Handler


def bind_free(preferred):
    for port in range(preferred, preferred + 50):
        try:
            return ThreadingHTTPServer(("127.0.0.1", port), None), port
        except OSError:
            continue
    srv = ThreadingHTTPServer(("127.0.0.1", 0), None)
    return srv, srv.server_address[1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=8787)
    ap.add_argument("--udp", type=int, default=47800)
    ap.add_argument("--serial", default="auto")
    ap.add_argument("--no-browser", action="store_true")
    args = ap.parse_args()

    hub = Hub()
    srv, port = bind_free(args.port)
    srv.RequestHandlerClass = make_handler(hub)
    srv.daemon_threads = True

    print("Lampview")
    if args.udp:
        threading.Thread(target=udp_loop, args=(hub, args.udp), daemon=True).start()
    if args.serial != "none":
        if serial is None:
            print("  USB: pyserial not installed; run with PlatformIO's Python for USB support")
        else:
            fixed = [p.strip() for p in args.serial.split(",")] if args.serial != "auto" else None
            threading.Thread(target=serial_watch, args=(hub, fixed), daemon=True).start()

    url = f"http://127.0.0.1:{port}/"
    print(f"  Log:  {hub.log_path}")
    print(f"  UI:   {url}")
    print("  Ctrl+C to stop.")
    sys.stdout.flush()
    if not args.no_browser:
        threading.Timer(0.5, webbrowser.open, args=(url,)).start()
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
