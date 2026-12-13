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
// CLOSE switches on between 5 cm (-54) and 30 cm (-60) and holds while touching.
// RSSI can't separate touching from 5 cm (~3 dB, inside the noise): the IMU must.
constexpr float kCloseEnter = -56.0f, kCloseExit = -59.0f;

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
constexpr uint32_t kKnockFreshMs = 1500;     // a knock this old no longer counts (allows for packet delay)
constexpr uint32_t kJoinWindowMs = 1000;     // T6: join the partner's TOUCH if we jolted this recently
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

}  // namespace cfg
