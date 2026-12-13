# UI handoff: driving animations from the state machine

For the UI engineers who will build the lamps' animations. Written 2026-12-13, at the end of the state-machine tuning sessions.

Each lamp runs the same proximity state machine. Its state changes say what the two people are doing with the lamps, so they are the cues for the animations. This page covers which events you can hook, what each one means, the timing to design around, and what is still changing.

Background reading: [`proximity-fsm.md`](proximity-fsm.md) is the full spec. [`proximity-fsm-detailed.png`](proximity-fsm-detailed.png) shows every rule on one diagram. [`../README.md`](../README.md) covers building, flashing and Lampview.

## The five states

The two lamps are halves of a heart: **hers on the left, mine on the right**, meeting at the seam.

| # | State | What the people are doing | Typical length |
|---|---|---|---|
| 1 | ALONE | The partner lamp is off or out of range (no packet for 6 s). | any |
| 2 | NEAR1 | The partner is in range, but not in the same room. | any |
| 3 | NEAR2 | The partner is nearby (same room, or within a few metres). | any |
| 4 | TOUCH | The two lamps were knocked together and are touching. | 3 s, then MERGE |
| 5 | MERGE | They are still touching after 3 s: the "together" state. | until separated |

The state numbers are sent over Bluetooth, so they won't be renumbered. NEAR1 and NEAR2 work, but their signal thresholds (-66 and -71 dBm) are placeholders: nothing has been measured beyond 30 cm yet.

## The transitions (T1–T13)

Each state change carries a T-number. The same numbers appear in the spec, the diagrams, the code, the telemetry and `tools/fsm_report.py`. Several transitions share the same from and to states but mean different things, so key animations on the T-number when the reason matters.

| T | From → to | Cause | What it means for an animation |
|---|---|---|---|
| T1 | any → ALONE | 6 s of silence | The partner has gone. Can happen from any state, including mid-MERGE. |
| T2 | ALONE → NEAR1 | a packet is heard | The partner appeared (switched on or came into range). |
| T3 | NEAR1 → NEAR2 | the signal got stronger | Coming closer. |
| T4 | NEAR2 → NEAR1 | the signal got weaker | Moving away. |
| T5 | NEAR2 → TOUCH | close, and both lamps jolted together (a mutual knock) | **The knock.** The main moment. |
| T6 | NEAR2 → TOUCH | the partner is already in TOUCH, and this lamp jolted in the last 3 s | The same knock, arriving late on this lamp. Treat it like T5. |
| T7 | TOUCH → NEAR2 | the signal dropped | Separated gently before MERGE. |
| T8 | TOUCH → NEAR2 | a jolt on either lamp | Bumped or pulled apart before MERGE. See "Still changing". |
| T9 | TOUCH → NEAR2 | the partner didn't confirm TOUCH within 1.5 s, or left it | **A false start.** Play it as a cancel, not a separation. |
| T10 | TOUCH → MERGE | 3 s in TOUCH, with the partner in TOUCH or MERGE | Becoming one. |
| T11 | MERGE → NEAR2 | the signal dropped | Separated gently. |
| T12 | MERGE → NEAR2 | a jolt on either lamp | Jolted apart. |
| T13 | MERGE → NEAR2 | the partner left MERGE | Following the partner out, so neither lamp is left showing the merged picture alone. |

There is no direct move from ALONE or NEAR1 to TOUCH. TOUCH always comes from NEAR2.

## Where to hook in

All the code is in `src/main.cpp` unless a path is given.

- **`onTransition(const fsm::Transition& tr, const prox::Estimate& e)`** is called once on each state change. `tr.from`, `tr.to`, `tr.id` (the T-number) and `tr.atMs` (in `millis()`) describe the change. This is the place to start or redirect an animation. Today it flashes the orb on TOUCH and calls `gOrb.setMerged(true/false)` on entering and leaving MERGE.
- **The state at any time:**
  - `gFsm.state()` is the current state.
  - `gFsm.enteredMs()` is when it was entered.
  - `gPeerFsmState` is the partner's state, from its last packet; 0 means unknown.
- **Values that change continuously,** for animation between transitions, are on the `prox::Estimate` from `gProx.get()`:
  - `closeness` runs from 0 (apart) to 1 (touching). The orb uses it to lean towards the seam.
  - `smoothedRssi` is the signal in dBm.
  - `peerPresent` says whether the partner is being heard.
- **Jolts:** `gBump.poll()` returns true when this lamp is knocked; the call site in `loop()` sends a `bump` event. A jolt is instant feedback, but it is noisy (see below), so don't treat it as a confirmed touch.

`src/proximity/fsm.*` is pure logic and is unit-tested on a PC (`bash tools/run_host_tests.sh`). If you change it, keep the spec, the diagrams and the tests in step (see `CLAUDE.md`).

## Timing to design around

These were measured on the real lamps in December 2026.

- **TOUCH arrives about 2 s after the lamps meet.** The signal is smoothed, so it takes that long to pass the touch threshold, and the knock is remembered while it catches up. For something on screen at the moment of contact, react to the local jolt, then confirm or cancel when TOUCH does or doesn't follow.
- **The two lamps enter TOUCH up to about 1 s apart.** In testing the gap was 0.2 s and 0.8 s. An animation that spans both screens can't assume both lamps start at the same moment.
- **TOUCH can be cancelled within 1.5 s (T9)** if the partner doesn't agree. A TOUCH-entry animation has to be interruptible.
- **MERGE follows 3 s after TOUCH**, and both lamps enter it within about 0.1–0.5 s of each other.
- **Any state can be left at any time** (T1 from anywhere, T8/T9 from TOUCH, T11–T13 from MERGE). Design animations that move towards the current state and can change direction mid-way. Fire-and-forget sequences will be cut off.

## Rendering constraints

- **The screen is 320x240 landscape.** Mine's stack is mounted upside down, so mine builds with `DISPLAY_ROTATION=2`. Draw in screen coordinates and the rotation is handled for you.
- **The seam is on the right edge of hers' screen and the left edge of mine's.** `OrbView` already uses this: role 0 (hers) leans right, role 1 (mine) leans left. Mine's visible screen area also sits about 5 mm lower than hers in the case (IDEAS.md D-12). This offset is not yet compensated.
- **Drawing the whole screen is slow.** Drawing and pushing a full 320x240 sprite takes about 56 ms, which limits full-screen animation to about 17 fps. The orb pushes a 160x160 sprite instead, and its frame time hasn't been measured. Drawing only the region that changes is much cheaper.
- **Drawing no longer costs knock detection.** The accelerometer is now buffered in hardware (`src/proximity/imu_fifo.*`), so long frames don't lose knocks.
- **Keep serial output light.** Heavy USB logging starves Bluetooth reception, and the packet rate sets how quickly touches are detected. Don't log every frame.
- **Colours must be `uint32_t` 0xRRGGBB.** A plain `int` literal passed to the graphics library is read as a different format and draws the wrong colour.
- **The compiler is C++11 (Arduino-ESP32 2.0.x).** No generic lambdas, and no brace-initialising structs that have default member initialisers.

## Getting started

1. **Bring the orb back.** The lamps currently show a text test screen. Build with `-DSTATUS_SCREEN=0` (or change the default in `include/config.h`) to get the orb, which is the starting point for animation work. The test screen stays useful for debugging: it shows both lamps' states, the last T-number and the signal.
2. **Build and flash:** `pio run -e hers -t upload` and `pio run -e mine -t upload`. Each lamp has its own build: the env sets its ID and rotation. Close Lampview before flashing, because it holds the serial ports.
3. **Watch the transitions** in Lampview (`tools/lampview/lampview.py`). Its event log shows every transition with its T-number on both lamps, and `tools/fsm_report.py` summarises a recorded session. Lampview also redraws the orb from telemetry, which helps when prototyping. Check against the real screen with its "Capture real screen" button, because the redraw can be wrong in the same way as the firmware.

## Still changing: don't hard-code around these

- **Knock detection is being reworked.** The accelerometer now runs at 400 Hz, but the bump threshold (0.25 g) was tuned at 100 Hz and is now too sensitive: lifting or setting down a lamp counts as a bump. Expect stray T8 and T12 exits, and a few extra `bump` events, until it is retuned. Entering TOUCH is less affected, because it needs both lamps to jolt together. A direction-aware knock rule is being explored (IDEAS.md I-21).
- **T8 (a jolt ends TOUCH) is on, but not confirmed as wanted.** In testing, putting the lamps back on their magnetic stands ended TOUCH.
- **The NEAR1/NEAR2 thresholds and their meaning** (other room vs same room) are not confirmed.
- **MERGE behaviour** (hers' orb crossing onto mine's screen, D-16) is marked "to be revisited".
- **Stable:** the five states and their numbers, and the T-numbers and their meanings.
