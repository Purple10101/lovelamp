# Lovelamp

Two "thinking of you" lamps, one each. When the lamps are near each other, an orb on each screen leans toward the other lamp. Knock them together and the orbs fuse. Keep them together for 3 s and hers' orb crosses onto mine's screen.

Each lamp is an M5Stack Core2 v1.3 on an M5GO Bottom2, in a 3D-printed heart-half case. The lamps talk over Bluetooth adverts: no pairing, no Wi-Fi needed.

**Where things stand, and why:** [IDEAS.md](IDEAS.md) logs every idea, decision (D-xx), implementation status and hardware finding. Read it first.

## Repo layout

| Path | What |
|---|---|
| `src/main.cpp` | Lamp firmware: the main loop, telemetry and the debug overlay |
| `src/proximity/` | Bluetooth link (`ble_link`), signal smoothing (`proximity`), IMU jolts (`bump`, fed at 400 Hz by the BMI270 FIFO in `imu_fifo`) and the proximity state machine (`fsm`) |
| `src/ui/orb_view.*` | The orb renderer, including the merge animation |
| `src/ui/status_view.*` | The test screen: state, signal and accelerometer as text. On by default while tuning (`STATUS_SCREEN` in `include/config.h`) |
| `src/net/telemetry.*` | Telemetry to Lampview, over USB serial or Wi-Fi (UDP) |
| `src/probe/` | A separate hardware-probe firmware (env `probe`) |
| `include/config.h` | All tuning values: thresholds and timings |
| `include/secrets.h` | Pair ID and Wi-Fi credentials. Gitignored: copy `secrets.example.h` |
| `docs/proximity-fsm.*` | The state machine: spec (`.md`), overview diagram (`.png`, drawn from the `.svg`) and a detailed one (`proximity-fsm-detailed.*`) |
| `docs/ui-handoff.md` | For UI work: the state-machine events to hook animations to, their timing, and what is still changing |
| `test/host/` | Host-side unit tests for the state machine |
| `tools/lampview/` | Lampview, the live dashboard for both lamps |
| `tools/fsm_report.py` | Summarises a Lampview log for tuning |
| `tools/knock_report.py` | Lists the knocks in a Lampview log by direction, grouped by mark (I-21) |
| `tools/rssi_capture.py` | Older raw RSSI capture from the serial CSV |
| `cad/` | Enclosure CAD (exports; the Fusion cloud document is the source of truth). See `cad/README.md` |
| `logs/` | Lampview logs (gitignored) |

## Build and flash

PlatformIO, with one environment per lamp. On Windows, `pio` and its Python live in `~/.platformio/penv/Scripts/`.

```sh
pio run -e mine -t upload --upload-port COM13
pio run -e hers -t upload --upload-port COM14
```

The COM numbers are whatever Windows assigns. Stop Lampview before flashing: it holds the lamps' serial ports open.

## Run Lampview

```sh
~/.platformio/penv/Scripts/python.exe tools/lampview/lampview.py
```

It opens http://127.0.0.1:8787/ (or the next free port), finds lamps on USB automatically, and listens for Wi-Fi telemetry on UDP 47800. Every message is logged to `logs/lampview-<time>.jsonl`. Use the Mark buttons to label test positions in the log.

## Tests and tuning

```sh
bash tools/run_host_tests.sh                                   # state machine unit tests (needs a host g++, e.g. MSYS2 ucrt64)
~/.platformio/penv/Scripts/python.exe tools/fsm_report.py      # report on the newest Lampview log
~/.platformio/penv/Scripts/python.exe tools/knock_report.py    # knocks by direction, per mark (add --trace for samples)
```

The report lists each transition with the rule that caused it (T1–T13), any time the lamps disagreed, and which jolts paired into mutual knocks.
