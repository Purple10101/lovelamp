# Notes for Claude sessions

Start with [README.md](README.md) (layout, commands) and [IDEAS.md](IDEAS.md) (decisions, status, hardware findings). Keep IDEAS.md current: add ideas and decisions as they come up, and never delete a row. Change its status instead.

## Toolchain (Windows)

- There is no system Python. Use `~/.platformio/penv/Scripts/python.exe` (it has pyserial) and `~/.platformio/penv/Scripts/pio.exe`.
- The host g++ is MSYS2: `export PATH="/c/msys64/ucrt64/bin:$PATH"` before `bash tools/run_host_tests.sh`.
- Arduino-ESP32 2.0.x compiles as **C++11**: no generic (`auto`) lambdas, and no brace-initialising structs that have default member initialisers.
- Stop Lampview before flashing: it holds the lamps' serial ports.
- Writing files from Python on Windows: pass `newline=""`, or you get CRLF. In Git-Bash heredocs, `\\` collapses; for patches containing backslashes, write a script file first.

## Hardware rules learned the hard way

- **Heavy serial output starves Bluetooth reception.** Keep USB telemetry at 5 Hz and 921600 baud (IDEAS.md, Hardware findings).
- **Display:** the Core2 is landscape (320x240) at rotation 0. Mine builds with `DISPLAY_ROTATION=2`, because its stack sits upside down in the case.
- **Check against the real screen:** before claiming the dashboard matches a lamp, use Lampview's "Capture real screen". The dashboard redraws from telemetry, so it can be wrong in the same way as the firmware.
- **The advert format (`LampAdv` in `src/proximity/ble_link.h`) is versioned.** After changing it, flash both lamps.
- **Timestamps:** compare `millis()` values wrap-safely, and never keep a raw timestamp around for weeks (see the jolt tracking in `src/proximity/fsm.*`).

## The state machine

The spec is `docs/proximity-fsm.md`, and the transition IDs T1–T13 are the same in the spec, the diagram, the code, the telemetry and `tools/fsm_report.py`. After changing `src/proximity/fsm.*`, run the host tests. If behaviour changes, also update the spec and redraw both diagrams (`docs/proximity-fsm.svg` and the detailed `docs/proximity-fsm-detailed.svg`, rendered to PNG with headless Chrome).
