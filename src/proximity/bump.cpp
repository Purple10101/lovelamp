#include "bump.h"

#include <M5Unified.h>

#include <cmath>

#include "config.h"

namespace bump {

bool Detector::poll(uint32_t nowMs) {
  if (!M5.Imu.update()) return false;  // no new sample
  float ax, ay, az;
  if (!M5.Imu.getAccel(&ax, &ay, &az)) return false;

  const float mag = sqrtf(ax * ax + ay * ay + az * az);
  const float dt = lastSampleMs_ == 0 ? 0.005f : (nowMs - lastSampleMs_) / 1000.0f;
  lastSampleMs_ = nowMs;

  if (!haveBaseline_) {
    baseline_ = mag;
    haveBaseline_ = true;
    return false;
  }
  const float jolt = fabsf(mag - baseline_);
  // Slow baseline (tau ~0.5 s) absorbs tilting and gravity; a knock is too fast to move it.
  baseline_ += (mag - baseline_) * (1.0f - expf(-dt / 0.5f));

  if (jolt > windowPeakG_) windowPeakG_ = jolt;
  if (jolt > screenPeakG_) screenPeakG_ = jolt;

  // Report sub-threshold jolts too (one per knock, 150 ms after its peak) so
  // the thresholds can be tuned from the logs.
  if (jolt > cfg::kJoltLogThresholdG && jolt > logPeak_) {
    logPeak_ = jolt;
    logPeakMs_ = nowMs;
  }
  if (logPeak_ > 0 && nowMs - logPeakMs_ > 150) {
    pendingLogG_ = logPeak_;
    logPeak_ = 0;
  }

  if (jolt >= cfg::kBumpThresholdG && nowMs - lastJoltMs_ > cfg::kBumpRefractoryMs) {
    lastJoltMs_ = nowMs;
    lastPeakG_ = jolt;
    if (++seq_ == 0) seq_ = 1;  // 0 means "never bumped"
    return true;
  }
  return false;
}

}  // namespace bump
