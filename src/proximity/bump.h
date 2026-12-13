#pragma once
// Detects a "bump": a sharp jolt on the IMU. On its own a jolt only means this
// lamp was knocked or handled. The proximity state machine (fsm.h) decides what
// it means: a mutual knock while close, or a jolt that separates the lamps.
#include <Arduino.h>

namespace bump {

class Detector {
 public:
  // Call as often as possible (every loop pass); reads the IMU.
  // Returns true on the pass where a new local jolt is detected.
  bool poll(uint32_t nowMs);

  uint8_t seq() const { return seq_; }          // advertised to the peer
  uint32_t lastJoltMs() const { return lastJoltMs_; }
  float lastPeakG() const { return lastPeakG_; }
  float baselineG() const { return baseline_; }

  // Largest jolt since the previous call (for telemetry sent at ~10 Hz, which
  // would otherwise miss short knocks between samples).
  float takeWindowPeakG() {
    const float p = windowPeakG_;
    windowPeakG_ = 0.0f;
    return p;
  }
  // The same, for the status screen, which runs on its own clock.
  float takeScreenPeakG() {
    const float p = screenPeakG_;
    screenPeakG_ = 0.0f;
    return p;
  }

  // A finished jolt worth logging (above kJoltLogThresholdG). Returns true once
  // per jolt and writes its peak; the caller decides where to report it.
  bool takeJoltLog(float* peakG) {
    if (pendingLogG_ <= 0.0f) return false;
    *peakG = pendingLogG_;
    pendingLogG_ = 0.0f;
    return true;
  }

 private:
  float baseline_ = 1.0f;  // slow average of |accel|, ~1 g at rest
  bool haveBaseline_ = false;
  uint32_t lastSampleMs_ = 0;
  uint32_t lastJoltMs_ = 0;
  uint8_t seq_ = 0;
  float lastPeakG_ = 0.0f;
  float logPeak_ = 0.0f;
  uint32_t logPeakMs_ = 0;
  float pendingLogG_ = 0.0f;
  float windowPeakG_ = 0.0f;
  float screenPeakG_ = 0.0f;
};

}  // namespace bump
