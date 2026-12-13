#include "ble_link.h"

#include <NimBLEDevice.h>

#include <cmath>

#include "config.h"
#include "secrets.h"

namespace ble {
namespace {

constexpr size_t kRingSize = 64;  // ~6 s of packets at ~10/s

portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;
PeerState gPeer;
RssiSample gRing[kRingSize];
size_t gRingHead = 0;   // next write index
size_t gRingCount = 0;

uint8_t gRole = 0;
uint8_t gR = 0, gG = 0, gB = 0;
uint32_t gPairHash = 0;
uint32_t gLastAdvRefreshMs = 0;
NimBLEAdvertising* gAdv = nullptr;

uint32_t fnv1a(const char* s) {
  uint32_t h = 2166136261u;
  while (*s) {
    h ^= static_cast<uint8_t>(*s++);
    h *= 16777619u;
  }
  return h;
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if (!dev->haveManufacturerData()) return;
    const std::string m = dev->getManufacturerData();
    if (m.size() < sizeof(LampAdv)) return;

    LampAdv a;
    memcpy(&a, m.data(), sizeof(a));
    if (a.company != kCompanyId || a.magic != kMagic || a.version < kAdvVersion) return;
    if (a.pairHash != gPairHash || a.role == gRole) return;

    const uint32_t now = millis();
    const int8_t rssi = static_cast<int8_t>(dev->getRSSI());

    portENTER_CRITICAL(&gMux);
    gRing[gRingHead] = {now, rssi};
    gRingHead = (gRingHead + 1) % kRingSize;
    if (gRingCount < kRingSize) gRingCount++;

    gPeer.everSeen = true;
    gPeer.lastSeenMs = now;
    gPeer.packetCount++;
    gPeer.r = a.r;
    gPeer.g = a.g;
    gPeer.b = a.b;
    gPeer.heardRssi = a.heardRssi;
    gPeer.fsmState = a.fsmState;
    gPeer.smoothedX10 = a.smoothedX10;
    if (a.bumpSeq != gPeer.bumpSeq) {
      // First packet carrying a new bump: back-date it by the age the peer
      // reported. Repeats of the same payload are ignored, because their age
      // field is stale.
      gPeer.bumpSeq = a.bumpSeq;
      gPeer.bumpAtMs = now - a.bumpAgeMs;
      gPeer.bumpFresh = true;
    }
    portEXIT_CRITICAL(&gMux);
  }

  void onScanEnd(const NimBLEScanResults&, int reason) override {
    // Scanning is meant to run forever; restart it if it ever stops.
    log_w("BLE scan ended (reason %d), restarting", reason);
    NimBLEDevice::getScan()->start(0, false, true);
  }
};

ScanCallbacks gScanCallbacks;

void pushAdvert(int8_t heard, int16_t smoothedX10, uint8_t bumpSeq, uint16_t bumpAge, uint8_t fsmState) {
  LampAdv a{};
  a.company = kCompanyId;
  a.magic = kMagic;
  a.version = kAdvVersion;
  a.pairHash = gPairHash;
  a.role = gRole;
  a.r = gR;
  a.g = gG;
  a.b = gB;
  a.heardRssi = heard;
  a.bumpSeq = bumpSeq;
  a.bumpAgeMs = bumpAge;
  a.fsmState = fsmState;
  a.smoothedX10 = smoothedX10;

  NimBLEAdvertisementData data;
  data.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  data.setManufacturerData(reinterpret_cast<const uint8_t*>(&a), sizeof(a));
  gAdv->setAdvertisementData(data);
}

}  // namespace

uint32_t pairHash() { return gPairHash; }

void begin(uint8_t role, uint32_t colour) {
  gRole = role;
  gR = (colour >> 16) & 0xFF;
  gG = (colour >> 8) & 0xFF;
  gB = colour & 0xFF;
  gPairHash = fnv1a(PAIR_ID);
  // A fresh boot reports bumpSeq 0; seed the peer's last-seen seq to match so
  // the first packet doesn't register as a bump.
  gPeer.bumpSeq = 0;

  NimBLEDevice::init("");
  NimBLEDevice::setPower(cfg::kTxPowerDbm);

  gAdv = NimBLEDevice::getAdvertising();
  gAdv->setConnectableMode(BLE_GAP_CONN_MODE_NON);
  gAdv->setMinInterval(cfg::kAdvIntervalUnits);
  gAdv->setMaxInterval(cfg::kAdvIntervalUnits + 16);
  pushAdvert(kNoRssi, kNoSmoothed, 0, 0xFFFF, 0);
  gAdv->start();

  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&gScanCallbacks, /*wantDuplicates=*/true);
  scan->setActiveScan(false);  // passive: we only need the advert itself
  scan->setInterval(cfg::kScanIntervalMs);
  scan->setWindow(cfg::kScanWindowMs);
  scan->setMaxResults(0);  // don't store results; callbacks only
  scan->start(0, false, true);
}

void service(uint32_t nowMs, int8_t myHeardRssi, float smoothedRssi, uint8_t bumpSeq, uint32_t lastBumpMs,
             uint8_t fsmState) {
  static uint8_t lastSeq = 0, lastState = 0;
  // Push immediately on a new bump or state change so the peer sees it with minimal delay.
  if (bumpSeq == lastSeq && fsmState == lastState && nowMs - gLastAdvRefreshMs < cfg::kAdvRefreshMs) return;
  lastSeq = bumpSeq;
  lastState = fsmState;
  gLastAdvRefreshMs = nowMs;

  const uint32_t age = bumpSeq == 0 ? 0xFFFF : nowMs - lastBumpMs;
  const int16_t sm = std::isnan(smoothedRssi) || smoothedRssi < -3000.0f || smoothedRssi > 3000.0f
                         ? kNoSmoothed
                         : static_cast<int16_t>(lroundf(smoothedRssi * 10.0f));
  pushAdvert(myHeardRssi, sm, bumpSeq, age > 0xFFFF ? 0xFFFF : static_cast<uint16_t>(age), fsmState);
}

PeerState takePeer() {
  portENTER_CRITICAL(&gMux);
  PeerState p = gPeer;
  gPeer.bumpFresh = false;
  portEXIT_CRITICAL(&gMux);
  return p;
}

size_t copySamples(uint32_t sinceMs, RssiSample* out, size_t max) {
  size_t n = 0;
  portENTER_CRITICAL(&gMux);
  for (size_t i = 0; i < gRingCount && n < max; i++) {
    const size_t idx = (gRingHead + kRingSize - gRingCount + i) % kRingSize;
    if (static_cast<int32_t>(gRing[idx].ms - sinceMs) >= 0) out[n++] = gRing[idx];
  }
  portEXIT_CRITICAL(&gMux);
  return n;
}

}  // namespace ble
