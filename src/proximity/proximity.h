#pragma once
// Turns noisy Bluetooth RSSI into one steady closeness value and a zone.
//
// Both lamps feed the filter the same two numbers (how I hear you, and how you
// say you hear me), so both estimates agree and the two orbs move in sync.
#include <Arduino.h>

#include "ble_link.h"

namespace prox {

enum class Zone : uint8_t { Apart = 0, Nearby = 1, Room = 2, Close = 3 };
const char* zoneName(Zone z);

struct Estimate {
  Zone zone = Zone::Apart;
  float closeness = 0.0f;       // 0 = apart, 1 = touching
  float smoothedRssi = -100.0f;
  int8_t myRssi = ble::kNoRssi;   // median of how we hear the peer (advertised back)
  int8_t peerRssi = ble::kNoRssi; // the peer's report of how it hears us
  float peerSmoothed = NAN;       // the peer's own smoothed signal (NAN = none, or stale)
  float combined = NAN;           // the value fed to the filter this tick
  float packetsPerSec = 0.0f;
  bool peerPresent = false;
};

class Estimator {
 public:
  // Call at a steady rate (~20 Hz).
  const Estimate& update(uint32_t nowMs, const ble::PeerState& peer);
  const Estimate& get() const { return est_; }

 private:
  Estimate est_;
  uint32_t lastMs_ = 0;
  uint32_t lastPacketCount_ = 0;
  uint32_t lastRateMs_ = 0;
  bool haveSmoothed_ = false;
};

}  // namespace prox
