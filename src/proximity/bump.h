#pragma once
// Detects a "bump": a sharp jolt on the IMU. On its own a jolt only means this
// lamp was knocked or handled. The proximity state machine (fsm.h) decides what
// it means: a mutual knock while close, or a jolt that separates the lamps.
#include <Arduino.h>

namespace bump {

// One knock, as measured per axis (a measurement aid, 2026-12-13): the lamp's
// trigger above still uses only the size of |a|, but this records which way the
// knock pushed, so we can learn whether direction separates a lamp-on-lamp
// knock from lifting, setting down or a bang on the table.
//
// All vectors are in the IMU's frame, in g, with gravity removed: d = a - gravity,
// where gravity is a slow per-axis average (tau 0.5 s) frozen at the knock's onset.
//
// Orientation (IDEAS.md D-11): seen from the front, hers is on the left and mine
// on the right. Both meet on their Core2's +X (speaker) side: hers' stack is
// upright, mine's is turned 180 degrees (so its IMU reads y = -1 g at rest). A
// knock at the seam pushes each lamp away from the seam, which is -X in each
// lamp's own frame: the same rule for both lamps. Seen from the front that is
// left for hers and right for mine, so their pushes are opposite.
// (Assumes the IMU's x is the stack's X; y is confirmed by gravity.)
inline float awayFromSeam(const float v[3]) { return -v[0]; }

struct Knock {
  static constexpr int kTrace = 16;  // 40 ms at 400 Hz
  uint32_t atMs = 0;        // first sample over the threshold
  uint16_t durMs = 0;       // onset to the last sample over the threshold
  uint16_t samples = 0;     // IMU samples in that span
  float grav[3] = {0, 0, 0};   // gravity at onset (points up: the IMU reads +1 g upwards)
  float first[3] = {0, 0, 0};  // d at the first sample over the threshold
  float peak[3] = {0, 0, 0};   // d at the largest |d|
  float peakG = 0;          // |d| at the peak
  float magPeakG = 0;       // the old measure, | |a| - baseline |, at its peak
  float up = 0;             // d.peak along "up", in g (+ = pushed upwards)
  float side = 0;           // horizontal share of d.peak, 0..1
  float firstSide = 0;      // the same for d.first
  float seam = 0;           // d.peak away from the seam, in g (+ = pushed away, as a seam knock does)
  float seamShare = 0;      // |d.peak along the seam axis| / |d.peak|, 0..1
  bool bump = false;        // the lamp's real trigger fired during this knock
  float trace[kTrace][3];   // d for the first kTrace samples from onset
  uint8_t traceN = 0;
};

class Detector {
 public:
  // Call once after M5.begin(): switches the BMI270 to 400 Hz with its FIFO on
  // (imu_fifo.h), or falls back to reading the latest sample.
  void begin();
  bool usingFifo() const { return fifo_; }

  // Call as often as possible (every loop pass); reads the IMU (the FIFO at
  // most every 5 ms, processing each sample at its own time).
  // Returns true on the pass where a new local jolt is detected.
  bool poll(uint32_t nowMs);

  // The latest accelerometer sample, g (for telemetry and the screen).
  void accel(float* x, float* y, float* z) const {
    *x = accel_[0];
    *y = accel_[1];
    *z = accel_[2];
  }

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

  // A finished knock (|d| over kJoltLogThresholdG). Returns true once per knock.
  bool takeKnock(Knock* out) {
    if (!knockReady_) return false;
    *out = done_;
    knockReady_ = false;
    return true;
  }
  // The last finished knock, for the screen (nullptr before the first).
  const Knock* lastKnock() const { return haveLast_ ? &last_ : nullptr; }
  const float* gravity() const { return grav_; }
  // How fast the IMU is really read (a measurement aid, 2026-12-13), over the
  // span since the previous call: new samples per second, loop passes (polls)
  // per second, and the longest gaps between them. A long poll gap means the
  // loop was busy elsewhere (the screen, BLE) and could not read the IMU.
  // With the FIFO, a "sample gap" is the longest time between drains, and
  // maxBatch the most samples drained at once (they waited in the FIFO).
  struct Rate {
    float sampleHz, pollHz, maxSampleGapMs, maxPollGapMs;
    int maxBatch;
  };
  Rate takeRate(uint32_t nowUs);
  float lastSampleHz() const { return lastSampleHz_; }
  float lastMaxPollGapMs() const { return lastMaxPollGapMs_; }

  // Largest per-axis |d| since the previous call (telemetry, like takeWindowPeakG).
  float takeWindowPeakDG() {
    const float p = windowPeakDG_;
    windowPeakDG_ = 0.0f;
    return p;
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

  // One accelerometer sample at its own time; dt = seconds since the previous one.
  bool sample(const float a[3], uint32_t nowMs, float dt);
  bool fifo_ = false;
  float accel_[3] = {0, 0, 1};
  int maxBatch_ = 0;

  // Per-axis knock measurement (see Knock).
  void finishKnock();
  float grav_[3] = {0, 0, 1};
  bool inKnock_ = false;
  uint32_t knockLastAboveMs_ = 0;
  Knock cur_, done_, last_;
  bool knockReady_ = false, haveLast_ = false;
  float windowPeakDG_ = 0.0f;

  // Read-rate measurement (see Rate).
  uint32_t rateStartUs_ = 0, lastPollUs_ = 0, lastSampleUs_ = 0;
  uint32_t polls_ = 0, samples_ = 0, maxPollGapUs_ = 0, maxSampleGapUs_ = 0;
  float lastSampleHz_ = 0.0f, lastMaxPollGapMs_ = 0.0f;
};

}  // namespace bump
