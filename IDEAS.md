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
| D-12 | 2026-11-21 | **Firmware impact of D-11:** mine must draw its display rotated 180 degrees relative to hers. Its LCD active area also sits about 5 mm lower than hers, because the LCD is offset in the glass, so the orb's Y offset needs compensating. In v1 the screen gap across the seam is about 2 x 6.7 mm of bezel + 2 x 1.6 mm of wall + 0.6 mm of clearance, roughly 17.2 mm or 135 px at 0.127 mm per pixel. | The firmware session needs this to align the orbs. | D-11, I-02 |
| D-13 | 2026-11-21 | Each half stands in its own magnet stand (I-19). This replaces the flat foot and the ballast (I-18). | Keeps the full heart point. Each half is stable on its own (16 degrees outward). | I-12, I-18, I-19 |

---

## Implementation status

| Area | Status | Where | Next step |
|---|---|---|---|
| BLE advertise and scan link | 🚧 Spike works | `src/proximity/ble_link.*` | Test on real hardware |
| RSSI to closeness and zone (median, EMA, hysteresis) | 🚧 Placeholder thresholds | `src/proximity/proximity.*`, `include/config.h` | Calibrate from the serial CSV with both lamps inside their enclosures |
| Bump detection and mutual-bump match | 🚧 Untuned | `src/proximity/bump.*` | Tune the jolt threshold on real knocks |
| Orb rendering (metaball fusion across screens) | 🚧 First pass | `src/ui/orb_view.*` | Restyle around the nuclei theme (I-01)? |
| Debug overlay and CSV logging | ✔️ Done | `src/main.cpp` | — |
| MQTT / Wi-Fi / cloud | ⏳ Not started | `include/secrets.example.h` (placeholders) | Pick the broker and design the topics |
| Laptop sender tool | ⏳ Not started | `tools/` (empty) | — |
| Settings in NVS | ⏳ Not started | — | — |
| OTA | ⏳ Not started | Partitions ready | — |
| CAD: electronics stack reference | ✔️ Done | `cad/` | Measure the real LCD window and the unmodelled ports |
| CAD: enclosure | 🚧 v1 heart-halves concept modelled, not yet printed | Generator `cad/scripts/heart_case_v1.py` (run in Fusion) | User review of the look. Then test-print one half. |
