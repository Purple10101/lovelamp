#include "bump.h"

#include <M5Unified.h>

#include <cmath>

#include "config.h"
#include "imu_fifo.h"

namespace bump {

namespace {
constexpr uint32_t kDrainEveryUs = 5000;  // drain the FIFO at most every 5 ms (~2 samples)
constexpr int kChunk = 40;                // samples per read into the stack buffer
}  // namespace

void Detector::begin() {
  fifo_ = imufifo::begin();
  if (!fifo_) {
    Serial.println("# imu: no FIFO, reading the latest sample each pass (M5.Imu.update)");
    return;
  }
  // Self-check: the FIFO's samples should match M5Unified's reading of the same chip.
  delay(40);
  float buf[kChunk][3];
  const int n = imufifo::read(buf, imufifo::available() < kChunk ? imufifo::available() : kChunk);
  float f[3] = {0, 0, 0};
  for (int i = 0; i < n; ++i)
    for (int a = 0; a < 3; ++a) f[a] += buf[i][a] / n;
  float r[3];
  M5.Imu.getAccel(&r[0], &r[1], &r[2]);
  Serial.printf("# imu check: fifo (%+.2f %+.2f %+.2f) from %d samples, registers (%+.2f %+.2f %+.2f)\n", f[0], f[1],
                f[2], n, r[0], r[1], r[2]);
}

bool Detector::poll(uint32_t nowMs) {
  const uint32_t us = micros();
  if (lastPollUs_ != 0 && us - lastPollUs_ > maxPollGapUs_) maxPollGapUs_ = us - lastPollUs_;
  lastPollUs_ = us;
  ++polls_;

  if (!fifo_) {  // fallback: the latest sample only
    if (!M5.Imu.update()) return false;
    if (lastSampleUs_ != 0 && us - lastSampleUs_ > maxSampleGapUs_) maxSampleGapUs_ = us - lastSampleUs_;
    lastSampleUs_ = us;
    ++samples_;
    float a[3];
    if (!M5.Imu.getAccel(&a[0], &a[1], &a[2])) return false;
    const float dt = lastSampleMs_ == 0 ? 0.01f : (nowMs - lastSampleMs_) / 1000.0f;
    lastSampleMs_ = nowMs;
    return sample(a, nowMs, dt);
  }

  if (lastSampleUs_ != 0 && us - lastSampleUs_ < kDrainEveryUs) return false;
  const int n = imufifo::available();
  if (n <= 0) return false;
  if (lastSampleUs_ != 0 && us - lastSampleUs_ > maxSampleGapUs_) maxSampleGapUs_ = us - lastSampleUs_;
  lastSampleUs_ = us;
  if (n > maxBatch_) maxBatch_ = n;

  // The newest sample was taken about now; each older one 1/ODR before it.
  const float dt = 1.0f / imufifo::kOdrHz;
  bool fired = false;
  float buf[kChunk][3];
  int done = 0;
  while (done < n) {
    const int m = imufifo::read(buf, n - done < kChunk ? n - done : kChunk);
    if (m <= 0) break;
    for (int i = 0; i < m; ++i) {
      const int age = n - 1 - (done + i);
      uint32_t t = nowMs - static_cast<uint32_t>(age * 1000.0f / imufifo::kOdrHz + 0.5f);
      if (lastSampleMs_ != 0 && static_cast<int32_t>(t - lastSampleMs_) < 0) t = lastSampleMs_;  // keep time monotonic
      lastSampleMs_ = t;
      if (sample(buf[i], t, dt)) fired = true;
    }
    done += m;
  }
  samples_ += done;
  return fired;
}

bool Detector::sample(const float a[3], uint32_t nowMs, float dt) {
  for (int i = 0; i < 3; ++i) accel_[i] = a[i];
  const float mag = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (!haveBaseline_) {
    baseline_ = mag;
    for (int i = 0; i < 3; ++i) grav_[i] = a[i];
    haveBaseline_ = true;
    return false;
  }
  const float jolt = fabsf(mag - baseline_);
  // Slow baseline (tau ~0.5 s) absorbs tilting and gravity; a knock is too fast to move it.
  const float k = 1.0f - expf(-dt / 0.5f);
  baseline_ += (mag - baseline_) * k;

  // Per axis: d = a - gravity, measured against gravity before this sample.
  float d[3];
  for (int i = 0; i < 3; ++i) d[i] = a[i] - grav_[i];
  const float dg = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (dg > windowPeakDG_) windowPeakDG_ = dg;
  const bool above = dg > cfg::kJoltLogThresholdG;
  if (!inKnock_ && above) {
    inKnock_ = true;
    cur_ = Knock();
    cur_.atMs = nowMs;
    for (int i = 0; i < 3; ++i) {
      cur_.grav[i] = grav_[i];
      cur_.first[i] = d[i];
    }
  }
  if (inKnock_) {
    if (above) knockLastAboveMs_ = nowMs;
    if (cur_.traceN < Knock::kTrace) {
      for (int i = 0; i < 3; ++i) cur_.trace[cur_.traceN][i] = d[i];
      ++cur_.traceN;
    }
    if (dg > cur_.peakG) {
      cur_.peakG = dg;
      for (int i = 0; i < 3; ++i) cur_.peak[i] = d[i];
    }
    if (jolt > cur_.magPeakG) cur_.magPeakG = jolt;
    if (above) {
      cur_.samples = cur_.samples + 1;
      cur_.durMs = static_cast<uint16_t>(nowMs - cur_.atMs);
    }
    // Over 150 ms below the threshold, or 1 s in all (carried, tilted): done.
    if (nowMs - knockLastAboveMs_ > 150 || nowMs - cur_.atMs > 1000) finishKnock();
  }
  for (int i = 0; i < 3; ++i) grav_[i] += (a[i] - grav_[i]) * k;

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
    if (inKnock_) cur_.bump = true;
    if (++seq_ == 0) seq_ = 1;  // 0 means "never bumped"
    return true;
  }
  return false;
}

Detector::Rate Detector::takeRate(uint32_t nowUs) {
  Rate r;
  const float s = rateStartUs_ == 0 ? 0.0f : (nowUs - rateStartUs_) / 1e6f;
  r.sampleHz = s > 0 ? samples_ / s : 0.0f;
  r.pollHz = s > 0 ? polls_ / s : 0.0f;
  r.maxSampleGapMs = maxSampleGapUs_ / 1000.0f;
  r.maxPollGapMs = maxPollGapUs_ / 1000.0f;
  if (s > 0) {
    lastSampleHz_ = r.sampleHz;
    lastMaxPollGapMs_ = r.maxPollGapMs;
  }
  rateStartUs_ = nowUs;
  r.maxBatch = maxBatch_;
  samples_ = polls_ = maxPollGapUs_ = maxSampleGapUs_ = 0;
  maxBatch_ = 0;
  return r;
}

// Splits a vector into its part along "up" (the unit gravity reading) and the
// horizontal rest; returns the horizontal share of its length, 0..1.
static float sideShare(const float v[3], const float up[3], float* alongUp) {
  const float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  const float u = v[0] * up[0] + v[1] * up[1] + v[2] * up[2];
  if (alongUp) *alongUp = u;
  if (len < 1e-6f) return 0.0f;
  const float h2 = len * len - u * u;
  return h2 > 0 ? sqrtf(h2) / len : 0.0f;
}

void Detector::finishKnock() {
  inKnock_ = false;
  float up[3];
  const float gl = sqrtf(cur_.grav[0] * cur_.grav[0] + cur_.grav[1] * cur_.grav[1] + cur_.grav[2] * cur_.grav[2]);
  for (int i = 0; i < 3; ++i) up[i] = gl > 0.1f ? cur_.grav[i] / gl : (i == 2 ? 1.0f : 0.0f);
  cur_.side = sideShare(cur_.peak, up, &cur_.up);
  cur_.firstSide = sideShare(cur_.first, up, nullptr);
  cur_.seam = awayFromSeam(cur_.peak);
  cur_.seamShare = cur_.peakG > 1e-6f ? fabsf(cur_.seam) / cur_.peakG : 0.0f;
  done_ = cur_;
  last_ = cur_;
  knockReady_ = true;
  haveLast_ = true;
}

}  // namespace bump
