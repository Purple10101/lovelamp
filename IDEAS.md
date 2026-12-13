# Lovelamp: Ideas, Decisions & Status

A running log of every idea, every decision, and how far each one has got.
Newest entries go at the bottom of each table. Never delete a row; change its status instead.

**Status key:** 💡 Idea · ❓ Open question · ✅ Decided · 🚧 In progress · ✔️ Done · 🅿️ Parked · ❌ Dropped

---

## Ideas

| ID | Idea | Added | Status | Notes |
|---|---|---|---|---|
| I-01 | **Theme: the bond is two nuclei fusing.** Each lamp's orb is a nucleus. Bringing the lamps together fuses the two nuclei into one. | 2026-11-21 | 💡 Idea | Fits the current orb, whose metaball fields already merge into one blob across both screens on touch. Could shape the visuals (glow, a flash on fusion), the sounds, the naming and the enclosure. |
| I-02 | **Proximity orb.** An always-on orb on each screen leans toward the partner lamp. The two orbs merge when the lamps touch and pull apart when the lamps are separated. Driven by BLE RSSI. | 2026-11-21 | 🚧 In progress | MVP feature 1. The spike runs; see Implementation. |
| I-03 | **Mutual bump.** Knock the lamps together. Both IMUs jolt at the same moment while BLE says they're touching, which triggers a flash and a vibration. | 2026-11-21 | 🚧 In progress | Code done, thresholds untuned. |
| I-04 | **Remote messages and light commands.** Send cute messages and light effects from the laptop to either lamp over MQTT, so the partner notices that something arrived. | 2026-11-21 | ✅ Decided (MVP) | MVP feature 2. Not started. |
| I-05 | **Tap-to-send.** Tap the lamp to tell the other lamp you're thinking of them. | — | ❓ Open | Is it in the MVP? Unconfirmed. |
| I-06 | **Picture messages** as well as text. | — | ❓ Open | Text only, or pictures too? Unconfirmed. |
| I-07 | **Quiet hours.** | — | 🅿️ Parked | From earlier notes. Secondary until confirmed. |
| I-08 | **On-device settings screen** that saves to NVS and overrides the build-flag defaults. | 2026-11-21 | 💡 Idea | A comment in `include/config.h` anticipates it. |
| I-09 | **Remote OTA firmware updates.** | 2026-11-21 | 💡 Idea | The partition table already has two OTA slots. |
| I-10 | **LED base** on the "hers" lamp. | 2026-11-21 | 💡 Idea | `HAS_LED_BASE=1` flag only. No code yet. |
| I-11 | **Custom enclosure** around the Core2 and Bottom2 stack. | 2026-11-21 | 🚧 In progress | The reference CAD model is done. The first concept is I-12. |
| I-12 | **Heart halves.** Each lamp is half of a heart. Pushed together, they make a whole heart, and the orbs merge across the seam. | 2026-11-21 | 🚧 In progress | v1 is modelled. With the magnet stand (I-19) the pair is 148 x 131 mm with a full point, about 135 mm tall on the stands and 28.3 mm deep. The user is still open to other ideas. |
| I-13 | **Magnets in the touching faces.** They snap the halves together, line up the screens for the orb merge, and the "clack" gives a crisp mutual bump (I-03). | 2026-11-21 | 🚧 In progress | v1: two 6x3 mm discs per lamp, both below the screen. Polarities alternate so only the right pairing attracts. |
| I-14 | **Glowing seam.** The Bottom2 LED bar on the touching side shines through a slot in the seam wall, so the join lights up when the lamps meet. | 2026-11-21 | 🚧 In progress | The slot is in v1. A translucent insert or white PLA would diffuse it. |
| I-15 | **Print the shell in white or natural PLA** so the Bottom2 LEDs make the whole lamp glow. | 2026-11-21 | 💡 Idea | Thick solid areas would glow unevenly. Hollowing the shell may help. |
| I-16 | **Power-button plunger.** A printed button that reaches the Core2 power button through the thick outer wall. | 2026-11-21 | 💡 Idea | In v1 the button sits about 18 mm deep in a tunnel and can't be pressed by finger. |
| I-17 | **Pogo-pin charging cradle** under each half, using the Bottom2's pogo pads. | 2026-11-21 | 💡 Idea | Phase 2. v1 charges over USB-C. |
| I-18 | **Ballast pocket in the foot** (coins, steel shot) for more stability. | 2026-11-21 | 🅿️ Parked (replaced by I-19) | The user felt the 40 mm foot cut off too much of the heart and chose a smaller flat plus ballast. v1 now has a 30 mm foot per half (heart 108 mm tall, up from 96.5) and a seam-side cavity of about 14 cm3. With lead shot a lone half tips at about 7 degrees outward, with steel shot about 5 degrees. With tungsten (pinewood-derby weights) it's about 13 degrees at 30 mm, or about 6 degrees at a 25 mm foot (heart 114 mm tall). Ballast can't go much further: the stack holds two-thirds of the mass, centred 29 mm from the seam. A full point would need a rear foot or a separate base. The generator still supports it (`ballast=True`). |
| I-19 | **Magnet stand** (the user's idea). Each half's point drops into a V-groove in its own small stand, open front and back. Magnets in the tip flat and in the groove floor snap it down, so it lifts off and clicks back. | 2026-11-21 | 🚧 In progress | v1: a 50 x 48 x 17 mm stand per half with a flat seam side, so the two stands meet. A lone half tips at 16 degrees outward and 18 degrees front or back, better than any foot or ballast option, and the full point is kept. All magnets are one size: 6x3 mm, 6 per lamp. Next: round the stand's top edges and add a lead-in chamfer to the groove. |
| I-20 | **Both Core2s the same way up** (the user's goal). This would remove D-11's 180-degree flip of mine. | 2026-12-02 | ❌ Dropped (2026-12-02: the user chose to keep D-11 as is) | With both screens in landscape, one lamp's port side (USB-C, power, Grove A) has to face the seam. Options: (A) keep landscape and seal the ports on mine's seam side, then charge through pogo contacts in the stand (I-17) or a right-angle USB-C pigtail; (B) keep the flip and fix it in firmware; (C) rotate both stacks 90 degrees into portrait so the seams get only the unused microSD and HY2.0 sides. Option C is recommended. Its -90-degree variant puts USB-C and the power button on top of each lobe. Awaiting the user's choice. |

---

## Decisions

| ID | Date | Decision | Why | Related |
|---|---|---|---|---|
| D-01 | 2026-11-21 | The MVP is the proximity orb (I-02) plus laptop-sent messages and light commands (I-04). | Keeps the scope small. Other features wait until these work. | I-02, I-04 |
| D-02 | 2026-11-21 | "Distance" means lamp-to-lamp proximity: BLE RSSI zones (Apart / Nearby / Room / Close) plus the IMU bump. Geolocation (IP, Wi-Fi, OwnTracks) is dropped. Beyond BLE range the lamps count as "apart", with no km shown. | Needs no location service and has no privacy cost for the partner. | I-02, I-03 |
| D-03 | 2026-11-21 | Hardware per lamp: an M5Stack Core2 v1.3 on an M5GO Bottom2. | — | I-11 |
| D-04 | 2026-11-21 | One firmware with two PlatformIO envs (`mine`, `hers`). Each device's role, ID and colour come from build flags. | Avoids two separate codebases. | — |
| D-05 | 2026-11-21 | The BLE link is connectionless. Each lamp advertises and scans, and the advert payload is versioned so it can grow (`LampAdvV1`, 16 bytes). Each lamp reports how it hears the other, so both compute the same closeness and their orbs stay in sync. | No pairing or connection to manage. Symmetric RSSI makes the two estimates agree. | I-02 |
| D-06 | 2026-11-21 | When the lamps stand side by side, hers goes on the LEFT and mine on the RIGHT. | The orb lean direction is fixed by role. | I-02 |
| D-07 | 2026-11-21 | The Fusion cloud document is the CAD source of truth. The files in `cad/` are exports. | — | I-11 |
| D-08 | 2026-11-21 | Messages go over an MQTT broker. A cloud broker (HiveMQ) is pencilled in. | The laptop and both lamps can reach it from anywhere. | I-04 |
| D-09 | 2026-11-21 | The enclosure is made on an FDM 3D printer. | The user's choice. | I-11 |
| D-10 | 2026-11-21 | Enclosure v1 is the heart-halves concept (I-12) with seam magnets (I-13). | The user wants to see it before deciding. Other ideas are still welcome. | I-12, I-13 |
| D-11 | 2026-11-21 | Both lamps touch on the Core2's speaker side (stack-local X+). Hers (left) keeps the stack upright. **Mine (right) has its stack rotated 180 degrees.** USB-C, the power button and Grove A therefore face outward on both lamps. | Keeps ports and the outer LED bar reachable. Only the speaker faces the seam. | D-06, I-12 |
| D-12 | 2026-11-21 | **Firmware impact of D-11:** mine must draw its display rotated 180 degrees relative to hers (done 2026-12-03: mine builds with `DISPLAY_ROTATION=2`; the Y-offset and gap below are still to do). Its LCD active area also sits about 5 mm lower than hers, because the LCD is offset in the glass, so the orb's Y offset needs compensating. In v1 the screen gap across the seam is about 2 x 6.7 mm of bezel + 2 x 1.6 mm of wall + 0.6 mm of clearance, roughly 17.2 mm or 135 px at 0.127 mm per pixel. | The firmware session needs this to align the orbs. | D-11, I-02 |
| D-13 | 2026-11-21 | Each half stands in its own magnet stand (I-19). This replaces the flat foot and the ballast (I-18). | Keeps the full heart point. Each half is stable on its own (16 degrees outward). | I-12, I-18, I-19 |
| D-14 | 2026-12-03 | **How the lamps sense touching: Bluetooth signal strength, confirmed by the accelerometer.** Signal strength (RSSI) alone sets the zone (Apart / Nearby / Room / Close) and how far the orb leans. A touch counts only when both IMUs jolt within the match window while the RSSI says Close. That latches a **Touching** state, which ends when the RSSI falls out of Close. Seam contacts and Hall sensors were considered and not chosen. | The user wants to keep the most freedom for later development: no extra hardware, and the case design isn't tied to contacts. RSSI alone can't tell touching from about 5 cm, so the bump supplies the certainty. | I-02, I-03, D-02, D-05 |
| D-15 | 2026-12-10 | **The firmware is built around finite state machines (FSMs).** The states and how they split into machines are under discussion. | The user's choice. Behaviour such as the latched Touching state (D-14) is easier to reason about, test and show on the dashboard as explicit states and transitions. | D-14, I-02, I-03 |
| D-16 | 2026-12-10 | **Proximity state machine v1:** ALONE → NEAR1 → NEAR2 → TOUCH → MERGE, from the user's drawing. TOUCH needs a mutual knock while the signal is close. MERGE follows after **3 s** in TOUCH, and **hers' orb crosses onto mine's screen** (to be revisited). Silence returns any state to ALONE. A jolt or a weak signal drops TOUCH and MERGE back to NEAR2. The lamps broadcast their state so they stay in step. Full spec: `docs/proximity-fsm.md`. | TOUCH is held as a state because the signal can't tell touching from 5 cm. | D-14, D-15 |
| D-17 | 2026-12-13 | **Entering TOUCH, refined.** (1) A mutual knock is remembered for 3 s (was 1.5 s), so a knock on contact still counts once the slow smoothed signal clears close-in. (2) **Agreement zone** (the user's idea): a reading down to 3 dB under close-in counts as close when the partner's own reading is above close-in. Each lamp broadcasts its smoothed signal for this (advert v3). (3) Entering TOUCH no longer vibrates. | (1) The signal takes ~2 s to pass -48 after contact. (2) The lamps differ by 1–3 dB, so near the threshold one could enter TOUCH alone and be thrown out by T9. (3) The user's choice. | D-16 |

---

## Implementation status

| Area | Status | Where | Next step |
|---|---|---|---|
| BLE advertise and scan link | ✔️ Works on both lamps (about 4–6 packets/s over USB telemetry) | `src/proximity/ble_link.*` | Advert v2 (2026-12-10) also carries the lamp's state-machine state; v3 (2026-12-13) also its smoothed signal |
| RSSI to closeness and zone (median, EMA, hysteresis) | 🚧 Close thresholds calibrated on bare lamps (2026-12-10); room thresholds still placeholders. APART-flicker bug fixed. | `src/proximity/proximity.*`, `include/config.h` | Measure 1 m / 2 m / 3 m / another room; recalibrate inside the enclosures |
| Bump detection | 🚧 Threshold lowered to 0.25 g from the first knock data | `src/proximity/bump.*` | Confirm with a proper knock test (`tools/fsm_report.py`) |
| Proximity state machine (D-16) | 🚧 Implemented 2026-12-10, 68 host tests pass; tuning on hardware | `src/proximity/fsm.*`, `test/host/`, `docs/proximity-fsm.md` | Tuning session: knocks, false touches, merge stability, separation, distances |
| Orb rendering (metaball fusion across screens) | 🚧 First pass | `src/ui/orb_view.*` | Restyle around the nuclei theme (I-01)? |
| Debug overlay and CSV logging | ✔️ Done | `src/main.cpp` | — |
| MQTT / Wi-Fi / cloud | ⏳ MQTT not started. Wi-Fi joining exists, for telemetry only | `src/net/telemetry.*`, `include/secrets.example.h` | Pick the broker and design the topics |
| Laptop sender tool | ⏳ Not started | — | — |
| Settings in NVS | ⏳ Not started | — | — |
| OTA | ⏳ Not started | Partitions ready | — |
| CAD: electronics stack reference | ✔️ Done | `cad/` | Measure the real LCD window and the unmodelled ports |
| CAD: enclosure | 🚧 v1 heart-halves concept modelled, not yet printed | Generator `cad/scripts/heart_case_v1.py` (run in Fusion) | The hers print plate is ready in `cad/print/` (made by `cad/scripts/print_plate.py`). Next: test-print it and check how the stack, magnets and stand fit. |
| Hardware probe firmware | 🚧 Flashed on the first device (2026-12-03) | `src/probe/probe_main.cpp`, env `probe` | Run the hands-on tests (vibration, speaker, mic, LEDs, display, touch) with someone watching |
| Lampview host dashboard | 🚧 Works over USB and shows the state machine (states, history bands, transitions); Wi-Fi code is in but needs credentials | `tools/lampview/`, `src/net/telemetry.*` | Add Wi-Fi credentials to `include/secrets.h` and check the packet rate with Wi-Fi on |
| Status test screen (replaces the orb while tuning) | ✔️ Done 2026-12-13, on both lamps. Shows the state (coloured band, T-number, time in state), the partner's state, packets/s, smoothed and raw dBm on a bar marked with the room and close thresholds, the accelerometer x/y/z and \|a\|, and a held jolt bar marked with the bump threshold. Packet rate unchanged (6–8/s) | `src/ui/status_view.*`, `STATUS_SCREEN` in `include/config.h` | Lampview still draws the orb from telemetry, so it won't match the real screen while this is on. Build with `-DSTATUS_SCREEN=0` for the orb |

---

## Hardware findings

What the real devices report, measured with the probe firmware (`pio run -e probe -t upload`).

| Date | Device | Finding | Why it matters |
|---|---|---|---|
| 2026-12-03 | First Core2 (COM13, BT MAC 8C:4F:00:99:E6:AA) | ESP32-D0WDQ6-V3 rev 3.1, 240 MHz dual core, 16 MB flash, 4 MB PSRAM, about 179 KB free internal heap. | There's plenty of room for sprites in PSRAM, and the 16 MB OTA partitions fit. |
| 2026-12-03 | Same | The **PMIC is an AXP192**, not the AXP2101 we expected on a v1.3. M5Unified read this from the chip itself. The IMU is a **BMI270**. | Use only the `M5.Power` API, never direct PMIC registers, so the firmware works whichever PMIC the second lamp has. Check the second device too. |
| 2026-12-03 | Same | The internal I²C bus has 0x34 (PMIC), 0x38 (touch), 0x51 (BM8563 RTC) and 0x68 (BMI270). The RTC isn't set (it reads the year 2000). | Set the RTC from NTP once Wi-Fi is up (needed for quiet hours, I-07). |
| 2026-12-03 | Same | At rest the IMU reads \|a\| of about 1.00–1.03 g, with gyro noise of about ±2 °/s. Picking it up gives \|a\| of 0.89–1.11 g and a gyro of up to 70 °/s. | This is the baseline for the bump threshold (`kBumpThresholdG = 0.7`): handling alone stays well under it. |
| 2026-12-03 | Same | BLE works: there are 15 background devices nearby, the strongest at -51 dBm. Wi-Fi works, but the best AP at the desk is only about -79 dBm. | RSSI zones must allow for other devices nearby. Weak Wi-Fi may affect MQTT reliability where the lamp sits. |
| 2026-12-03 | Same | On USB, the battery read 92 %, 4038 mV, charging at about 320 mA, with VBUS at 5.13 V. | Power readings work. |
| 2026-12-03 | Both lamps | **Heavy serial output starves Bluetooth reception.** Packets received per second, with the lamps on a desk at about -52 dBm: no telemetry 6.9 / 6.8; 10 Hz JSON at 115200 baud 2.9 / 0–2.9; the JSON built but not printed 6.9 / 6.8; 10 Hz at 921600 baud 5.0 / 5.8; 5 Hz at 921600 baud 6.6 / 6.8. Caching the power readings made no difference. | Keep serial output light in the lamp firmware. Serial now runs at 921600. Telemetry goes over Wi-Fi when it's up, and at only 5 Hz over USB. Re-check the packet rate whenever a feature adds serial or CPU load, because packet rate sets how quickly touch is detected. |
| 2026-12-03 | Both lamps | **The display rotation was wrong.** The spike called `setRotation(1)`, which on the Core2 gives a 240x320 portrait screen. The UI is laid out for 320x240, so hers' orb was drawn off-screen and mine's appeared top-middle. The Core2 panel is natively landscape at **rotation 0**. Fixed: the rotation is now a per-env build flag (hers 0; mine 2 for the 180-degree flip in D-11/D-12). The firmware reports an error at boot if the screen isn't 320x240, and sends its real size to Lampview, which warns on a mismatch. Confirmed with real screenshots. | Lampview's "Capture real screen" reads the actual pixels over USB, so check the real screens whenever the drawing code changes. A capture takes about 10–15 s, and that lamp misses Bluetooth packets meanwhile. |
| 2026-12-10 | Both lamps, bare (no case), on USB, on a desk | **First RSSI calibration** (`logs/lampview-20261210-121817.jsonl`). Smoothed median over 30 s at each position: touching **-51.4** (range -53 to -49); 5 cm **-54.1**; 30 cm **-60.2**; touching again during the knock test **-50.5**. Each direction differs by 1–3 dB (mine hears hers a little weaker). Positions of 1 m and beyond weren't measured yet. | Touching and 5 cm are only ~3 dB apart, about the same as the noise, so RSSI can say "within ~10 cm" but not "touching". This confirms D-14: the IMU has to confirm the touch. The placeholders were wrong: `kCloseEnter` -46 was almost never reached (CLOSE showed only briefly), and with `kRssiTouch` -40, closeness when touching was only ~0.75–0.80, right at the 0.75 mutual-bump gate. |
| 2026-12-10 | Both lamps | **Knocks are weak on the IMU.** Tapping the lamps together gave jolts of only ~0.3–0.4 g on each; handling and placing a lamp gave 0.3–0.6 g. Nothing reached `kBumpThresholdG` 0.7, so no bump or mutual bump fired. Only one or two clearly mutual knocks were logged. | Jolt size alone can't tell a knock from handling. The two lamps jolting together while close has to do the work. The threshold needs lowering (to ~0.25 g?) after a proper knock test. |
| 2026-12-10 | Both lamps | **Bug: one-sample APART flicker.** About once a minute per lamp, a single update showed `present=0`, `peer=-128` and zone APART while packets were flowing normally. Cause: `loop()` reads `now = millis()` at the top, and a BLE packet can arrive (and set `lastSeenMs`) before `takePeer()`. Then `nowMs - peer.lastSeenMs` in `proximity.cpp` underflows (unsigned) to ~4 billion, so the peer looks 49 days stale. | It knocks the zone down to APART, then back up through NEARBY/ROOM, so it would break a latched Touching state (D-14). Each flicker also pulls the smoothed RSSI down ~1 dB. **Fixed 2026-12-10**: a `lastSeenMs` newer than `now` now counts as age 0. |
| 2026-12-13 | Both lamps, bare, on USB | **Touch threshold moved to -48 dBm.** Watching the new status screen, the user found -48 a good line for touching. `kCloseEnter` changed from -56 to -48; `kCloseExit` stays -59, so a touch isn't dropped by noise. The 2026-12-10 log had touches reading as low as -57, so check that every real touch now gets past -48. | A knock now enters TOUCH only when the lamps are really together, not at 5 cm. If touches start getting missed, lower it a little. |
