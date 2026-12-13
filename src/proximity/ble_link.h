#pragma once
// Bluetooth link between the two lamps. No connection: each lamp broadcasts a
// small advertisement and passively scans for the other's.
#include <Arduino.h>

namespace ble {

// Wire format of the manufacturer-specific advertisement data. Versioned:
// receivers accept any version >= kAdvVersion whose payload is at least this
// long, so newer firmware can append fields without breaking older lamps.
// v2 (2026-12-10) appended fsmState. v3 (2026-12-13) appended smoothedX10.
// Both lamps must run v3 or newer.
struct __attribute__((packed)) LampAdv {
  uint16_t company;    // 0xFFFF = Bluetooth SIG "internal/testing" ID
  uint8_t magic;       // 'L'
  uint8_t version;     // 1
  uint32_t pairHash;   // FNV-1a of PAIR_ID; ignore anything else
  uint8_t role;        // 0 = hers, 1 = mine
  uint8_t r, g, b;     // sender's colour
  int8_t heardRssi;    // how loudly the sender hears US (kNoRssi = not at all)
  uint8_t bumpSeq;     // increments on every local bump
  uint16_t bumpAgeMs;  // ms since that bump, at the time this payload was set
  uint8_t fsmState;    // sender's proximity state (fsm::State), 0 = unknown
  int16_t smoothedX10; // sender's smoothed signal, tenths of a dBm (kNoSmoothed = none)
};
static_assert(sizeof(LampAdv) == 19, "advert layout changed");  // + 3 flags + 2 AD header = 24 of 31 bytes
constexpr uint8_t kAdvVersion = 3;
constexpr int16_t kNoSmoothed = INT16_MIN;

constexpr int8_t kNoRssi = -128;
constexpr uint16_t kCompanyId = 0xFFFF;
constexpr uint8_t kMagic = 'L';

// One snapshot of what we know about the peer, copied out of the BLE task.
struct PeerState {
  bool everSeen = false;
  uint32_t lastSeenMs = 0;    // arrival time of the latest packet
  uint32_t packetCount = 0;   // total packets received (for packets/s)
  uint8_t r = 255, g = 255, b = 255;
  int8_t heardRssi = kNoRssi; // the peer's report of how it hears us
  uint8_t bumpSeq = 0;
  uint32_t bumpAtMs = 0;      // our-clock estimate of when the peer bumped
  bool bumpFresh = false;     // a new bumpSeq arrived since the last take
  uint8_t fsmState = 0;       // the peer's proximity state (fsm::State), 0 = unknown
  int16_t smoothedX10 = kNoSmoothed;  // the peer's smoothed signal, tenths of a dBm
};

// Raw RSSI samples (how we hear the peer), oldest first.
struct RssiSample {
  uint32_t ms;
  int8_t rssi;
};

void begin(uint8_t role, uint32_t colour);

// Refreshes the advertisement payload. Call often; rate-limited internally,
// except that a new bump or a new state is pushed straight away.
// smoothedRssi is this lamp's smoothed signal (NAN = none).
void service(uint32_t nowMs, int8_t myHeardRssi, float smoothedRssi, uint8_t bumpSeq, uint32_t lastBumpMs,
             uint8_t fsmState);

// Copies the peer state (and clears bumpFresh).
PeerState takePeer();

// Copies up to `max` raw samples newer than `sinceMs` into `out`; returns the count.
size_t copySamples(uint32_t sinceMs, RssiSample* out, size_t max);

uint32_t pairHash();

}  // namespace ble
