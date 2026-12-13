#include "proximity.h"

#include <algorithm>
#include <cmath>

#include "config.h"

namespace prox {

const char* zoneName(Zone z) {
  switch (z) {
    case Zone::Apart: return "APART";
    case Zone::Nearby: return "NEARBY";
    case Zone::Room: return "ROOM";
    case Zone::Close: return "CLOSE";
  }
  return "?";
}

namespace {

int8_t medianRssi(uint32_t nowMs) {
  ble::RssiSample s[64];
  const size_t n = ble::copySamples(nowMs - cfg::kMedianWindowMs, s, 64);
  if (n == 0) return ble::kNoRssi;
  int8_t v[64];
  for (size_t i = 0; i < n; i++) v[i] = s[i].rssi;
  std::nth_element(v, v + n / 2, v + n);
  return v[n / 2];
}

}  // namespace

const Estimate& Estimator::update(uint32_t nowMs, const ble::PeerState& peer) {
  const float dt = lastMs_ == 0 ? 0.05f : (nowMs - lastMs_) / 1000.0f;
  lastMs_ = nowMs;

  // Packets per second, over ~1 s windows (a link-health metric for the debug view).
  if (nowMs - lastRateMs_ >= 1000) {
    est_.packetsPerSec = (peer.packetCount - lastPacketCount_) * 1000.0f / (nowMs - lastRateMs_);
    lastPacketCount_ = peer.packetCount;
    lastRateMs_ = nowMs;
  }

  // A packet can arrive between the loop reading millis() and takePeer(), so
  // lastSeenMs may be a few ms NEWER than nowMs. Plain unsigned subtraction would
  // then wrap to ~49 days and flicker the peer to "absent" for one update.
  const uint32_t peerAgeMs = peer.lastSeenMs > nowMs ? 0 : nowMs - peer.lastSeenMs;
  est_.peerPresent = peer.everSeen && peerAgeMs < cfg::kApartTimeoutMs;
  est_.myRssi = medianRssi(nowMs);
  const bool peerReportFresh = peer.everSeen && peerAgeMs < cfg::kPeerReportStaleMs &&
                               peer.heardRssi != ble::kNoRssi;
  est_.peerRssi = peerReportFresh ? peer.heardRssi : ble::kNoRssi;
  est_.peerSmoothed = peer.everSeen && peerAgeMs < cfg::kPeerReportStaleMs && peer.smoothedX10 != ble::kNoSmoothed
                          ? peer.smoothedX10 / 10.0f
                          : NAN;

  // Average both directions when we have both, so the lamps agree.
  if (est_.myRssi != ble::kNoRssi && est_.peerRssi != ble::kNoRssi) {
    est_.combined = (est_.myRssi + est_.peerRssi) * 0.5f;
  } else if (est_.myRssi != ble::kNoRssi) {
    est_.combined = est_.myRssi;
  } else if (est_.peerRssi != ble::kNoRssi) {
    est_.combined = est_.peerRssi;
  } else {
    est_.combined = NAN;
  }

  if (!est_.peerPresent) {
    // Drift down to "far" so the orbs separate gracefully, not instantly.
    est_.combined = NAN;
    est_.smoothedRssi += (cfg::kRssiFar - 10.0f - est_.smoothedRssi) * (1.0f - expf(-dt / 2.0f));
    est_.zone = Zone::Apart;
  } else if (!std::isnan(est_.combined)) {
    if (!haveSmoothed_) {
      // Start from the first real reading rather than ramping up from -100.
      est_.smoothedRssi = est_.combined;
      haveSmoothed_ = true;
    }
    const float alpha = 1.0f - expf(-dt / cfg::kSmoothTauS);
    est_.smoothedRssi += alpha * (est_.combined - est_.smoothedRssi);

    // Zone state machine with hysteresis.
    Zone z = est_.zone == Zone::Apart ? Zone::Nearby : est_.zone;
    const float s = est_.smoothedRssi;
    if (z == Zone::Nearby && s > cfg::kRoomEnter) z = Zone::Room;
    if (z == Zone::Room && s > cfg::kCloseEnter) z = Zone::Close;
    if (z == Zone::Close && s < cfg::kCloseExit) z = Zone::Room;
    if (z == Zone::Room && s < cfg::kRoomExit) z = Zone::Nearby;
    est_.zone = z;
  }

  const float c = (est_.smoothedRssi - cfg::kRssiFar) / (cfg::kRssiTouch - cfg::kRssiFar);
  est_.closeness = std::min(1.0f, std::max(0.0f, c));
  return est_;
}

}  // namespace prox
