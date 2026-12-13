# Proximity state machine

v1, 2026-12-10. Based on the user's hand-drawn design (S1–S5), refined in discussion. See IDEAS.md D-14 to D-16.

**Implemented 2026-12-10:** `src/proximity/fsm.h/.cpp` (pure logic, no hardware calls), wired up in `src/main.cpp`. Tests: `test/host/fsm_test.cpp`, run with `tools/run_host_tests.sh` (needs a host g++, e.g. MSYS2). Tuning values: `include/config.h`. Tuning report from a Lampview log: `tools/fsm_report.py`.

Both lamps run this machine. Each lamp works out its own state from its own sensors and from what its partner broadcasts. The rules below keep the two lamps in the same state, which MERGE depends on.

![Proximity state machine](proximity-fsm.png)

**Detailed version,** with every rule's exact guard, the thresholds on a ruler, and the inputs and timers: [proximity-fsm-detailed.png](proximity-fsm-detailed.png).

The PNGs are rendered from `proximity-fsm.svg` and `proximity-fsm-detailed.svg` (edit the SVG, then re-render with headless Chrome at 2x, e.g. `chrome --headless=new --force-device-scale-factor=2 --window-size=2400,1600 --screenshot=out.png file:///.../proximity-fsm-detailed.svg`; the overview is 1860x890). The Mermaid version below is the same machine as text.

```mermaid
stateDiagram-v2
    [*] --> ALONE
    ALONE --> NEAR1: packet heard
    NEAR1 --> NEAR2: signal > room-in
    NEAR2 --> NEAR1: signal < room-out
    NEAR2 --> TOUCH: close enough AND mutual knock
    TOUCH --> NEAR2: signal < close-out, OR jolt, OR partner disagrees
    TOUCH --> MERGE: held 3 s AND partner in TOUCH/MERGE
    MERGE --> NEAR2: signal < close-out, OR jolt, OR partner left
    NEAR1 --> ALONE: 6 s silence
    NEAR2 --> ALONE: 6 s silence
    TOUCH --> ALONE: 6 s silence
    MERGE --> ALONE: 6 s silence
```

## States

| ID | State | Meaning | On entry | On exit |
|---|---|---|---|---|
| S1 | ALONE | Partner not heard. Also the state at boot. | — | — |
| S2 | NEAR1 | Partner heard, but weakly. | — | — |
| S3 | NEAR2 | Partner heard strongly. Up to "within ~10 cm": the signal can't tell touching from 5 cm apart. | — | — |
| S4 | TOUCH | Together, confirmed by a mutual knock. Held until something says they parted. | Start the 3 s merge timer. Start the 1 s settle window. | — |
| S5 | MERGE | Still together after 3 s. Hers' orb has crossed onto mine's screen. | Play the merge animation (hers' orb crosses to mine). | Play the reverse (hers' orb returns home). Always runs, whatever the reason for leaving, including silence. |

The orb's lean toward the partner stays continuous (driven by closeness). The states don't replace it; they add the discrete events: touch, merge and separation.

## Inputs

Evaluated every proximity tick (50 ms).

| Input | Meaning |
|---|---|
| `present` | A packet from the partner arrived within the last 6 s. |
| `s` | Smoothed signal strength in dBm (median, then EMA, averaged across both directions). |
| `jolt` | Either lamp's IMU jolted above the bump threshold. The partner's jolts arrive in its broadcast. |
| `s_peer` | The partner's own smoothed signal strength, from its broadcast (`LampAdv` v3). Unknown if stale. |
| `close enough` | `s > close-in`; or, inside the **agreement zone**, `s > close-in − 3 dB` AND `s_peer > close-in`. |
| `mutual knock` | Both lamps jolted within 0.5 s of each other, the newer jolt at most 3 s ago. Each jolt pair counts once only. |
| `peer state` | The partner's current state, from its broadcast (needs a new state field in the advert payload). |
| `time in state` | Time since this lamp entered its current state. |

## Transitions

Checked in this order every tick; the first match wins.

| # | From | To | When | Why |
|---|---|---|---|---|
| T1 | any except ALONE | ALONE | `!present` (6 s of silence) | A partner switched off or out of range. Applies everywhere, so MERGE can't be stranded. |
| T2 | ALONE | NEAR1 | a packet is heard | — |
| T3 | NEAR1 | NEAR2 | `s > room-in` | — |
| T4 | NEAR2 | NEAR1 | `s < room-out` | Hysteresis: room-out is lower than room-in. |
| T5 | NEAR2 | TOUCH | close enough AND mutual knock AND the re-touch lockout is over | A jolt on one lamp alone isn't enough: picking a lamp up jolts it as much as a knock. |
| T6 | NEAR2 | TOUCH | partner is in TOUCH AND close enough AND this lamp jolted in the last 3 s | Join: the partner saw the matching knock but this lamp missed the partner's jolt packet. |
| T7 | TOUCH | NEAR2 | `s < close-out` | Moved apart beyond ~20–30 cm. |
| T8 | TOUCH | NEAR2 | a jolt on either lamp, after the 1 s settle window | Nudged or pulled apart. The signal can't tell 10 cm apart from touching, so re-touching needs a fresh knock. |
| T9 | TOUCH | NEAR2 | the partner hasn't reported TOUCH or MERGE within 1.5 s of this lamp entering TOUCH; or it did, and has since reported NEAR2 or lower | The lamps must agree. |
| T10 | TOUCH | MERGE | time in TOUCH ≥ 3 s AND partner is in TOUCH or MERGE | Both merge within ~0.5 s of each other. |
| T11 | MERGE | NEAR2 | `s < close-out` | Pulled apart gently, with no jolt. |
| T12 | MERGE | NEAR2 | a jolt on either lamp | "Jolt apart". |
| T13 | MERGE | NEAR2 | partner reports NEAR2 or lower | Follow the partner out, so hers' orb never sits on mine's screen alone. |

Not transitions: staying in ALONE while there are no packets (the self-loop in the drawing).

## Guard details

- **Settle window:** jolts in the first 1 s of TOUCH are ignored. The knock itself rings on, and the magnets may bounce.
- **Knock memory (3 s):** the smoothed signal takes about 2 s to climb past close-in after the lamps meet (a 1.5 s median, the partner's report ~0.2 s behind, then the smoothing). A knock on contact is therefore remembered for 3 s, and TOUCH follows as soon as the signal is close enough. Added 2026-12-13; it was 1.5 s.
- **Agreement zone (3 dB):** the two lamps' readings differ by 1–3 dB and update at different moments, so near close-in one lamp could pass while the other just missed, and T9 then threw the first one out. Inside the zone, the partner's stronger reading carries this lamp over. Both apply the same rule to the same pair of values, so they decide alike. Added 2026-12-13, the user's idea.
- **Re-touch lockout:** for 1 s after leaving TOUCH or MERGE for NEAR2, mutual knocks are ignored. Pulling the lamps apart jolts both of them, which looks just like a knock, and must not count as a new touch.
- **Each jolt is used once:** a jolt that causes one transition can't cause another.

## Values

Starting points from the 2026-12-10 calibration (bare lamps, on USB). Recheck inside the enclosures.

| Name | Value | Source |
|---|---|---|
| room-in / room-out | -66 / -71 dBm | Placeholder: no data at 1 m or beyond yet |
| close-in / close-out | -48 / -59 dBm | close-in: the user's reading of the status screen, 2026-12-13 (was -56, from the 2026-12-10 calibration: touching -51, 5 cm -54, 30 cm -60). close-out unchanged |
| Jolt threshold | ~0.25 g | Knocks measured 0.3–0.4 g. Confirm with a proper knock test |
| Agreement zone | 3 dB (down to -51) | The lamps' readings differ by 1–3 dB |
| Mutual-knock window | 0.5 s | — |
| Knock memory / T6 join window | 3 s / 3 s | The smoothed signal takes ~2 s to pass close-in after contact (was 1.5 s / 1 s) |
| Silence timeout | 6 s | — |
| Merge delay (t) | 3 s | The user's choice |
| Settle window / re-touch lockout | 1 s / 1 s | To tune |
| Partner-agreement timeout | 1.5 s | About 3 broadcast intervals at ~5 packets/s |

## Implementation notes

- **Jolts are tracked inside the machine.** The firmware passes only the timestamp of each lamp's latest jolt. The machine notes a jolt when that timestamp changes, marks it used once it causes a transition, and forgets it after 60 s. Comparing raw timestamps weeks apart breaks wrap-safe maths after 2^31 ms (~24.8 days of uptime), which made ancient knocks look fresh; a test covers 25 days.
- **The re-touch lockout is a flag plus a start time,** for the same reason.
- **The partner's state and smoothed signal travel in the advert** (`LampAdv` v2 added `fsmState`, v3 added `smoothedX10`, tenths of a dBm). A state change is pushed immediately rather than waiting for the 200 ms refresh.
- **Entering TOUCH** flashes the orb (in orb mode). It no longer buzzes (the user's choice, 2026-12-13). **Entering MERGE** starts the crossing animation (`OrbView::setMerged`, 1.2 s); leaving MERGE by any rule plays it back.
- **A single lamp's bump** no longer flashes the orb: at the 0.25 g threshold, handling a lamp also counts as a bump.

## Decided

- t = 3 s (2026-12-10).
- Hers' orb crosses onto mine's screen in MERGE (2026-12-10, to be revisited).
- T8 (a jolt ends TOUCH) is implemented and on by default (`kJoltEndsTouch`), pending the user's confirmation.

## Open

- NEAR1 vs NEAR2: is the line between them "another room" vs "same room"? That decides where room-in goes and which distances to measure next.
- T8 (a jolt ends TOUCH as well as MERGE) is an addition to the drawing. Confirm.
- What the screens show in each state, beyond the merge.
