#pragma once
// Build-flag defaults (set per env in platformio.ini) and tuning constants.
// Values saved in NVS from a settings screen will override these later.

#ifndef DEVICE_ROLE
#define DEVICE_ROLE 1          // 0 = hers, 1 = mine
#endif
#ifndef DEVICE_ID
#define DEVICE_ID "mine"
#endif
#ifndef HAS_LED_BASE
#define HAS_LED_BASE 0
#endif
#ifndef DEFAULT_COLOUR
#define DEFAULT_COLOUR 0x40A0FF  // 0xRRGGBB
#endif

// ---------------------------------------------------------------------------
// Bluetooth link
// ---------------------------------------------------------------------------
namespace cfg {

// Advertising interval in 0.625 ms units (160 = 100 ms; the legacy
// non-connectable minimum).
constexpr uint16_t kAdvIntervalUnits = 160;
// How often the payload (heard RSSI, bump info) is refreshed.
constexpr uint32_t kAdvRefreshMs = 200;
// Scan timing. A window below the interval leaves airtime for Wi-Fi later.
constexpr uint16_t kScanIntervalMs = 100;
constexpr uint16_t kScanWindowMs = 80;
// Fixed TX power, so RSSI readings stay comparable (dBm).
constexpr int8_t kTxPowerDbm = 3;

// ---------------------------------------------------------------------------
// Proximity estimation. All RSSI values are in dBm.
// First calibration 2026-12-10 (bare lamps on USB, on a desk; see IDEAS.md
// Hardware findings): smoothed touching -51, 5 cm -54, 30 cm -60. The close
// values below come from that. The room values are still placeholders (no data
// at 1 m or beyond yet). Recalibrate inside the real enclosures.
// ---------------------------------------------------------------------------
constexpr uint32_t kMedianWindowMs = 1500;  // raw samples used for the median
constexpr float kSmoothTauS = 0.6f;         // EMA time constant
constexpr uint32_t kPeerReportStaleMs = 2000;
constexpr uint32_t kApartTimeoutMs = 6000;  // no packets -> APART

constexpr float kRssiFar = -85.0f;    // closeness 0 (placeholder)
constexpr float kRssiTouch = -50.0f;  // closeness 1: touching measured -51.4 / -50.5

// Zone thresholds with hysteresis (enter when above, leave when below).
constexpr float kRoomEnter = -66.0f, kRoomExit = -71.0f;  // placeholders
// Entering TOUCH needs the signal above -48 (2026-12-13: the user watched the
// status screen and found -48 a good line for touching; it was -56). Leaving
// needs it below -59 (unchanged, ~30 cm apart), so a touch isn't dropped by
// noise; a jolt (T8/T12) catches a separation the signal is too slow to see.
constexpr float kCloseEnter = -48.0f, kCloseExit = -59.0f;
// Agreement zone: a reading down to kCloseEnter - this still counts as close
// when the partner's own reading is above kCloseEnter (the lamps differ by 1-3 dB).
constexpr float kCloseAgreeDb = 3.0f;

// ---------------------------------------------------------------------------
// Bump detection (IMU)
// ---------------------------------------------------------------------------
// Knocks measured 0.3-0.4 g on 2026-12-10 (handling a lamp: 0.3-0.6 g), so a
// jolt alone can't tell a knock from handling; the state machine needs BOTH
// lamps to jolt together while close.
constexpr float kBumpThresholdG = 0.25f;    // jolt above the gravity baseline
constexpr float kJoltLogThresholdG = 0.15f; // log smaller jolts, for tuning
constexpr uint32_t kBumpRefractoryMs = 700;
constexpr uint32_t kBumpMatchWindowMs = 500;  // both lamps' jolts must be this close = mutual knock

// ---------------------------------------------------------------------------
// Proximity state machine (docs/proximity-fsm.md). Times in ms.
// ---------------------------------------------------------------------------
// A knock is remembered this long. The smoothed signal takes ~2 s to climb
// past close-in after the lamps meet, so a knock on contact must outlast that.
constexpr uint32_t kKnockFreshMs = 3000;     // was 1500
constexpr uint32_t kJoinWindowMs = 3000;     // T6: join the partner's TOUCH if we jolted this recently (was 1000)
constexpr uint32_t kTouchSettleMs = 1000;    // ignore jolts this soon after entering TOUCH (ring-down, magnets)
constexpr uint32_t kRetouchLockoutMs = 1000; // ignore knocks this long after leaving TOUCH/MERGE
constexpr uint32_t kPeerAgreeMs = 1500;      // T9: the partner must confirm TOUCH within this
constexpr uint32_t kMergeDelayMs = 3000;     // T10: time in TOUCH before MERGE (user's choice)
constexpr bool kJoltEndsTouch = true;        // T8: a jolt also ends TOUCH (not just MERGE)
constexpr uint32_t kMergeAnimMs = 1200;      // orb crossing animation

// ---------------------------------------------------------------------------
// Orb rendering
// ---------------------------------------------------------------------------
constexpr int kScreenW = 320, kScreenH = 240;
// The Core2's panel is natively landscape (320x240) at rotation 0, upright with
// the touch buttons below the screen. Rotation 1 or 3 gives portrait (240x320).
// Mine's stack sits upside down in the heart case (D-11/D-12), so mine draws
// at rotation 2 (set per env in platformio.ini) to look upright in the case.
// Out of the case, mine's picture therefore looks upside down. That's expected.
#ifndef DISPLAY_ROTATION
#define DISPLAY_ROTATION 0
#endif
constexpr uint8_t kDisplayRotation = DISPLAY_ROTATION;
constexpr int kOrbCentreY = 140;
constexpr float kOrbRadius = 38.0f;  // metaball radius
constexpr int kOrbSprite = 160;      // square sprite around the orb (internal RAM)
// Virtual gap between the two screens when the lamps touch (bezels + shell), px.
constexpr float kBezelGapPx = 24.0f;
constexpr uint32_t kFrameMs = 25;  // ~40 fps cap

// Test screen: show the state, signal and accelerometer as text instead of
// the orb, while the state machine is tuned (src/ui/status_view.h).
// Build with -DSTATUS_SCREEN=0 to get the orb back.
#ifndef STATUS_SCREEN
#define STATUS_SCREEN 1
#endif
constexpr bool kStatusScreen = STATUS_SCREEN;
constexpr uint32_t kStatusFrameMs = 100;  // 10 fps: drawing and pushing the full screen takes ~56 ms (measured 2026-12-13)

}  // namespace cfg
