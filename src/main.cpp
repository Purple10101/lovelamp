// Thinking-of-You Lamps: Bluetooth proximity spike.
//
// What this build does:
//  - broadcasts a small BLE advert and scans for the partner lamp
//  - turns RSSI into a smoothed closeness value + zone (APART/NEARBY/ROOM/CLOSE)
//  - runs the proximity state machine ALONE/NEAR1/NEAR2/TOUCH/MERGE
//    (docs/proximity-fsm.md): TOUCH needs a mutual knock while close
//  - draws a test screen (state, signal, accelerometer; STATUS_SCREEN=1, the
//    default while tuning), or the orb, which leans toward the partner, fuses
//    with it on touch, and in MERGE hers' orb crosses onto mine's screen
//  - prints CSV over serial for calibrating the thresholds in config.h
//  - sends JSON telemetry (serial '@' lines, plus UDP over Wi-Fi if configured)
//    for the host viewer in tools/lampview
//
// Tap the screen to toggle the debug overlay.
#include <M5Unified.h>

#include <cmath>

#include "config.h"
#include "net/telemetry.h"

#ifndef SERIAL_BAUD
#define SERIAL_BAUD 921600
#endif
#ifndef TELEMETRY_PERIOD_MS
#define TELEMETRY_PERIOD_MS 100  // over Wi-Fi; 0 disables periodic telemetry (events still go out)
#endif
#ifndef TELEMETRY_SERIAL_PERIOD_MS
#define TELEMETRY_SERIAL_PERIOD_MS 200  // over USB when Wi-Fi is down (kept low: see IDEAS.md)
#endif
#include "proximity/ble_link.h"
#include "proximity/bump.h"
#include "proximity/fsm.h"
#include "proximity/proximity.h"
#include "ui/orb_view.h"
#include "ui/status_view.h"

namespace {

prox::Estimator gProx;
bump::Detector gBump;
fsm::Machine gFsm;
ui::OrbView gOrb;
ui::StatusView gStatus;

bool gDebug = true;
uint32_t gLastProxMs = 0, gLastFrameMs = 0, gLastDebugMs = 0, gLastCsvMs = 0;
uint32_t gPeerBumpMs = 0;
uint32_t gLastMutualMs = 0;  // last entry into TOUCH (a confirmed touch)
uint8_t gPeerFsmState = 0;
uint32_t gPeerColour = 0xFFFFFF;
uint32_t gVibeOffMs = 0;
uint32_t gMsgSeq = 0;  // shared by telemetry and events, so the viewer can de-duplicate
uint32_t gLastTelemetryMs = 0, gLastCfgMs = 0;
uint32_t gDrawMaxUs = 0;  // longest screen draw since the last telemetry (read-rate measurement)
float gLastDrawMaxMs = 0.0f;  // the same, as last reported, for the status screen

// ---------------------------------------------------------------------------
// Telemetry for the host viewer
// ---------------------------------------------------------------------------
class Json {
 public:
  Json(char* buf, size_t cap) : buf_(buf), cap_(cap) { raw("{"); }
  Json& raw(const char* s) {
    while (*s && n_ + 1 < cap_) buf_[n_++] = *s++;
    buf_[n_] = '\0';
    return *this;
  }
  Json& key(const char* k) {
    if (!first_) raw(",");
    first_ = false;
    raw("\"");
    raw(k);
    return raw("\":");
  }
  Json& str(const char* k, const char* v) { return key(k).raw("\"").raw(v).raw("\""); }
  Json& num(const char* k, long v) {
    char t[16];
    snprintf(t, sizeof(t), "%ld", v);
    return key(k).raw(t);
  }
  Json& flt(const char* k, float v, int dp = 2) {
    if (std::isnan(v) || std::isinf(v)) return key(k).raw("null");
    char t[24];
    snprintf(t, sizeof(t), "%.*f", dp, v);
    return key(k).raw(t);
  }
  Json& vec(const char* k, const float* v, int n, int dp = 3) {
    key(k);
    return arr(v, n, dp);
  }
  Json& arr(const float* v, int n, int dp = 3) {
    raw("[");
    for (int i = 0; i < n; ++i) {
      char t[16];
      snprintf(t, sizeof(t), "%s%.*f", i ? "," : "", dp, v[i]);
      raw(t);
    }
    return raw("]");
  }
  Json& hex(const char* k, uint32_t rgb) {
    char t[8];
    snprintf(t, sizeof(t), "%06lX", (unsigned long)(rgb & 0xFFFFFF));
    return str(k, t);
  }
  size_t finish() {
    raw("}");
    return n_;
  }

 private:
  char* buf_;
  size_t cap_, n_ = 0;
  bool first_ = true;
};

// Starts a message with the fields every message carries.
Json beginMsg(char* buf, size_t cap) {
  Json j(buf, cap);
  j.num("v", 1).str("id", DEVICE_ID).num("role", DEVICE_ROLE).num("n", ++gMsgSeq).num("t", millis());
  return j;
}

long ageOr(uint32_t now, uint32_t ms) { return ms == 0 ? -1 : long(now - ms); }

// Unused since TOUCH stopped buzzing (2026-12-13); kept for message alerts (I-04).
__attribute__((unused)) void vibrate(uint8_t level, uint32_t ms) {
  M5.Power.setVibration(level);
  gVibeOffMs = millis() + ms;
}

void sendEvent(const char* ev, float g = NAN) {
  char buf[160];
  Json j = beginMsg(buf, sizeof(buf));
  j.str("ev", ev);
  if (!std::isnan(g)) j.flt("g", g);
  j.num("bseq", gBump.seq());
  const size_t len = j.finish();
  net::send(buf, len);
}

// One knock, measured per axis (bump::Knock): the raw material for deciding
// whether the direction of a knock can tell a lamp-on-lamp knock from handling.
void sendKnock(const bump::Knock& k) {
  char buf[1024];
  Json j = beginMsg(buf, sizeof(buf));
  j.str("ev", "knock").num("at", k.atMs).flt("g", k.peakG, 3).flt("mg", k.magPeakG, 3).num("bump", k.bump);
  j.flt("side", k.side, 3).flt("fside", k.firstSide, 3).flt("up", k.up, 3);
  j.flt("seam", k.seam, 3).flt("sshare", k.seamShare, 3);
  j.num("n", k.samples).num("dur", k.durMs);
  j.vec("grav", k.grav, 3).vec("first", k.first, 3).vec("peak", k.peak, 3);
  j.key("tr").raw("[");
  for (int i = 0; i < k.traceN; ++i) {
    if (i) j.raw(",");
    j.arr(k.trace[i], 3, 2);
  }
  j.raw("]");
  j.num("bseq", gBump.seq());
  const size_t len = j.finish();
  net::send(buf, len);
  Serial.printf("# knock %.2fg seam %+.2f side %.0f%% up %+.2f%s  peak (%+.2f %+.2f %+.2f)  n=%u %ums\n", k.peakG,
                k.seam, k.side * 100, k.up, k.bump ? " BUMP" : "", k.peak[0], k.peak[1], k.peak[2],
                (unsigned)k.samples, (unsigned)k.durMs);
}

void sendTelemetry(uint32_t now) {
  const prox::Estimate& e = gProx.get();
  const ui::OrbState& o = gOrb.state();
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
  gBump.accel(&ax, &ay, &az);     // the detector's latest sample
  M5.Imu.getGyro(&gx, &gy, &gz);  // reads the data registers (the FIFO holds accel only)

  char buf[1024];
  Json j = beginMsg(buf, sizeof(buf));
  // Proximity
  j.str("zone", prox::zoneName(e.zone)).flt("close", e.closeness, 3).num("present", e.peerPresent);
  // State machine
  j.num("st", static_cast<int>(gFsm.state())).num("pst", gPeerFsmState).num("stms", ageOr(now, gFsm.enteredMs()));
  j.num("tid", gFsm.last().id);
  j.num("my", e.myRssi).num("peer", e.peerRssi).flt("comb", e.combined, 1).flt("smooth", e.smoothedRssi, 1);
  j.flt("psm", e.peerSmoothed, 1).flt("pps", e.packetsPerSec, 1);
  // Bump / IMU
  j.flt("jolt", gBump.takeWindowPeakG(), 3).flt("djolt", gBump.takeWindowPeakDG(), 3).flt("base", gBump.baselineG(), 3);
  // How fast the IMU is really read: samples/s, loop passes/s, longest gaps, longest screen draw (ms).
  const bump::Detector::Rate rate = gBump.takeRate(micros());
  gLastDrawMaxMs = gDrawMaxUs / 1000.0f;
  j.flt("imuhz", rate.sampleHz, 0).flt("imugap", rate.maxSampleGapMs, 1).flt("loophz", rate.pollHz, 0);
  j.flt("loopgap", rate.maxPollGapMs, 1).flt("drawms", gLastDrawMaxMs, 1);
  j.num("imubatch", rate.maxBatch).num("imufifo", gBump.usingFifo());
  gDrawMaxUs = 0;
  j.flt("ax", ax, 3).flt("ay", ay, 3).flt("az", az, 3).flt("gx", gx, 1).flt("gy", gy, 1).flt("gz", gz, 1);
  j.num("bseq", gBump.seq()).num("bage", ageOr(now, gBump.lastJoltMs()));
  j.num("pbage", ageOr(now, gPeerBumpMs)).num("mage", ageOr(now, gLastMutualMs));
  // Orb, as drawn
  j.flt("ocx", o.cx, 1).flt("ocy", o.cy, 1).flt("orad", o.radius, 2).flt("obri", o.bright, 3);
  j.flt("owht", o.white, 3).flt("opres", o.presence, 3).num("odir", o.dir).num("omut", o.mutualFlash);
  j.flt("opcx", o.pcx, 1).flt("omrg", o.merge, 3);
  j.hex("col", DEFAULT_COLOUR).hex("pcol", gPeerColour).num("dbg", gDebug);
  // Power / system / network
  // Power readings are several I2C transactions each; refresh them every 2 s, not every message.
  static uint32_t powerMs = 0;
  static int batt = 0, mv = 0, vbus = 0, chg = 0;
  if (powerMs == 0 || now - powerMs >= 2000) {
    powerMs = now;
    batt = M5.Power.getBatteryLevel();
    mv = M5.Power.getBatteryVoltage();
    chg = M5.Power.isCharging() == m5::Power_Class::is_charging;
    vbus = M5.Power.getVBUSVoltage();
  }
  j.num("batt", batt).num("mv", mv).num("chg", chg).num("vbus", vbus);
  j.num("heap", ESP.getFreeHeap()).num("wifi", net::wifiRssi()).str("ip", net::ipString());

  // Tuning constants, every 2 s, so the viewer can draw the thresholds.
  if (gLastCfgMs == 0 || now - gLastCfgMs >= 2000) {
    gLastCfgMs = now;
    j.flt("cFar", cfg::kRssiFar, 1).flt("cTouch", cfg::kRssiTouch, 1);
    j.flt("cRoomIn", cfg::kRoomEnter, 1).flt("cRoomOut", cfg::kRoomExit, 1);
    j.flt("cCloseIn", cfg::kCloseEnter, 1).flt("cCloseOut", cfg::kCloseExit, 1);
    j.flt("cBumpG", cfg::kBumpThresholdG, 2).num("cMergeMs", cfg::kMergeDelayMs).num("cJoltEnds", cfg::kJoltEndsTouch);
    j.flt("cGap", cfg::kBezelGapPx, 1).num("cSprite", cfg::kOrbSprite).flt("cOrbR", cfg::kOrbRadius, 1);
    // The real screen geometry, so the viewer can tell if its copy can't match.
    j.num("dispW", M5.Display.width()).num("dispH", M5.Display.height()).num("rot", M5.Display.getRotation());
  }
  const size_t len = j.finish();
  // Over Wi-Fi only when it is up: heavy serial output costs Bluetooth packets (see IDEAS.md).
  net::send(buf, len, /*toSerial=*/!net::wifiUp());
}

void drawDebug(const prox::Estimate& e) {
  auto& d = M5.Display;
  d.startWrite();
  d.fillRect(0, 0, cfg::kScreenW, 36, TFT_BLACK);
  if (gDebug) {
    d.setTextColor(TFT_DARKGREY, TFT_BLACK);
    d.setTextSize(1);
    d.setCursor(4, 4);
    d.printf("%s  %-5s peer:%-5s close:%.2f  pkt/s:%.1f", DEVICE_ID, fsm::name(gFsm.state()),
             fsm::name(static_cast<fsm::State>(gPeerFsmState)), e.closeness, e.packetsPerSec);
    d.setCursor(4, 18);
    d.printf("me:%4d  peer:%4d  smooth:%6.1f  jolt:%.2fg", e.myRssi, e.peerRssi, e.smoothedRssi,
             gBump.lastPeakG());
  }
  d.endWrite();
}

// The test screen (STATUS_SCREEN=1): state, signal and accelerometer as text.
void drawStatus(uint32_t now) {
  const prox::Estimate& e = gProx.get();
  ui::StatusInputs in;
  in.state = static_cast<uint8_t>(gFsm.state());
  in.peerState = gPeerFsmState;
  in.lastTid = gFsm.last().id;
  in.inStateMs = now - gFsm.enteredMs();
  in.peerPresent = e.peerPresent;
  in.rssi = e.smoothedRssi;
  in.peerSmoothed = e.peerSmoothed;
  in.myRssi = e.myRssi;
  in.peerRssi = e.peerRssi;
  in.packetsPerSec = e.packetsPerSec;
  gBump.accel(&in.ax, &in.ay, &in.az);  // the detector's latest sample
  in.joltG = gBump.takeScreenPeakG();
  in.lastBumpG = gBump.seq() == 0 ? 0.0f : gBump.lastPeakG();
  in.bumpAgeMs = gBump.seq() == 0 ? UINT32_MAX : now - gBump.lastJoltMs();
  in.imuHz = gBump.lastSampleHz();
  in.loopGapMs = gBump.lastMaxPollGapMs();
  in.drawMs = gLastDrawMaxMs;
  in.knock = gBump.lastKnock();
  in.knockAgeMs = in.knock ? now - in.knock->atMs : UINT32_MAX;
  for (int i = 0; i < 3; ++i) in.grav[i] = gBump.gravity()[i];
  gStatus.frame(now, in);
}

// Entry/exit actions of the proximity state machine.
void onTransition(const fsm::Transition& tr, const prox::Estimate& e) {
  Serial.printf("# fsm %s -> %s (T%u) rssi=%.1f\n", fsm::name(tr.from), fsm::name(tr.to), (unsigned)tr.id, e.smoothedRssi);
  {
    char buf[200];
    Json j = beginMsg(buf, sizeof(buf));
    j.str("ev", "fsm").num("from", static_cast<int>(tr.from)).num("to", static_cast<int>(tr.to)).num("tid", tr.id);
    j.flt("rssi", e.smoothedRssi, 1).num("pst", gPeerFsmState);
    const size_t len = j.finish();
    net::send(buf, len);
  }

  if (tr.to == fsm::State::Touch) {  // a confirmed touch: flash (no buzz: the user's choice, 2026-12-13)
    gLastMutualMs = tr.atMs;
    gOrb.flash(true);
    sendEvent("mutual");
  }
  if (tr.to == fsm::State::Merge) gOrb.setMerged(true);
  if (tr.from == fsm::State::Merge) gOrb.setMerged(false);  // whatever the reason, the orb goes home
}

// Sends the real screen contents over USB, for checking the host viewer's copy.
// Format: a text line "SHOT <w> <h> <bytes>\n", then w*h*3 raw RGB bytes, then
// "\n". Takes ~2.5 s at 921600 baud; Bluetooth packets are missed meanwhile.
void sendScreenshot() {
  const int w = M5.Display.width(), h = M5.Display.height();
  static uint8_t line[320 * 3];
  if (w > 320) return;
  Serial.flush();
  Serial.printf("SHOT %d %d %d\n", w, h, w * h * 3);
  for (int y = 0; y < h; y++) {
    M5.Display.readRectRGB(0, y, w, 1, line);
    Serial.write(line, w * 3);
  }
  Serial.write('\n');
}

// One-letter commands from the host over USB.
void pollSerialCommands() {
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == 'S') sendScreenshot();
  }
}

}  // namespace

void setup() {
  auto m5cfg = M5.config();
  m5cfg.serial_baudrate = 0;  // we start Serial ourselves, with a bigger TX buffer
  M5.begin(m5cfg);
  // Telemetry adds ~5 KB/s; a large buffer keeps Serial writes from blocking the loop.
  Serial.setTxBufferSize(8192);
  Serial.begin(SERIAL_BAUD);
  M5.Display.setRotation(cfg::kDisplayRotation);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setBrightness(120);

  Serial.printf("\n# lamp %s (role %d) booting, IMU=%d\n", DEVICE_ID, DEVICE_ROLE, (int)M5.Imu.getType());
  // The accelerometer's own settings (read-rate measurement, 2026-12-13). On the
  // BMI270 (I2C 0x68), ACC_CONF 0x40 holds the output data rate in its low 4 bits
  // (8 = 100 Hz, 12 = 1600 Hz) and the filter mode above; ACC_RANGE 0x41 (0 = 2 g .. 3 = 16 g).
  if (M5.Imu.getType() == m5::imu_t::imu_bmi270) {
    const uint8_t accConf = M5.In_I2C.readRegister8(0x68, 0x40, 400000);
    const uint8_t accRange = M5.In_I2C.readRegister8(0x68, 0x41, 400000);
    Serial.printf("# imu BMI270 ACC_CONF=0x%02X (odr code %u) ACC_RANGE=0x%02X\n", accConf, accConf & 0x0F, accRange);
  }
  gBump.begin();  // 400 Hz with the FIFO on (prints the settings and a self-check)
  if (M5.Display.width() != cfg::kScreenW || M5.Display.height() != cfg::kScreenH) {
    Serial.printf("# ERROR: display is %dx%d at rotation %d, but the UI is laid out for %dx%d\n",
                  M5.Display.width(), M5.Display.height(), (int)M5.Display.getRotation(), cfg::kScreenW,
                  cfg::kScreenH);
  }
  ble::begin(DEVICE_ROLE, DEFAULT_COLOUR);
  Serial.printf("# pairHash=%08lx  free heap=%u  largest block=%u\n", (unsigned long)ble::pairHash(),
                ESP.getFreeHeap(), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));

  if (cfg::kStatusScreen) gStatus.begin();
  else gOrb.begin(DEVICE_ROLE);
  net::begin(DEVICE_ID);
  sendEvent("boot");
  Serial.println("t_ms,my_rssi,peer_rssi,combined,smoothed,closeness,zone,pkt_s");
}

void loop() {
  M5.update();
  const uint32_t now = millis();
  pollSerialCommands();

  if (!cfg::kStatusScreen && M5.Touch.getDetail().wasClicked()) {
    gDebug = !gDebug;
    gLastDebugMs = 0;
  }
  if (gVibeOffMs != 0 && static_cast<int32_t>(now - gVibeOffMs) >= 0) {
    M5.Power.setVibration(0);
    gVibeOffMs = 0;
  }

  // IMU: poll every pass so short knocks aren't missed.
  if (gBump.poll(now)) {
    // No orb flash here: at this threshold, handling a lamp also counts as a bump.
    Serial.printf("# local bump seq=%u\n", gBump.seq());
    sendEvent("bump", gBump.lastPeakG());
  }
  float joltG;
  if (gBump.takeJoltLog(&joltG)) {
    Serial.printf("# jolt peak=%.2fg%s\n", joltG, joltG >= cfg::kBumpThresholdG ? " (BUMP)" : "");
    sendEvent("jolt", joltG);
  }
  bump::Knock knock;
  if (gBump.takeKnock(&knock)) sendKnock(knock);

  // Proximity at ~20 Hz.
  if (now - gLastProxMs >= 50) {
    gLastProxMs = now;
    const ble::PeerState peer = ble::takePeer();
    const prox::Estimate& e = gProx.update(now, peer);
    gPeerColour = (uint32_t(peer.r) << 16) | (uint32_t(peer.g) << 8) | peer.b;
    if (peer.bumpFresh) gPeerBumpMs = peer.bumpAtMs;
    gPeerFsmState = e.peerPresent ? peer.fsmState : 0;

    fsm::Inputs in;
    in.nowMs = now;
    in.present = e.peerPresent;
    in.rssi = e.smoothedRssi;
    in.peerRssi = std::isnan(e.peerSmoothed) ? -100.0f : e.peerSmoothed;
    in.localJoltMs = gBump.lastJoltMs();
    in.peerJoltMs = gPeerBumpMs;
    in.peerState = static_cast<fsm::State>(gPeerFsmState);
    if (gFsm.update(in)) onTransition(gFsm.last(), e);

    ble::service(now, e.myRssi, e.peerPresent ? e.smoothedRssi : NAN, gBump.seq(), gBump.lastJoltMs(),
                 static_cast<uint8_t>(gFsm.state()));
  } else {
    // Push a fresh advert straight away after a local bump.
    const prox::Estimate& e = gProx.get();
    ble::service(now, e.myRssi, e.peerPresent ? e.smoothedRssi : NAN, gBump.seq(), gBump.lastJoltMs(),
                 static_cast<uint8_t>(gFsm.state()));
  }

  const uint32_t drawStartUs = micros();
  if (cfg::kStatusScreen) {
    if (now - gLastFrameMs >= cfg::kStatusFrameMs) {
      gLastFrameMs = now;
      drawStatus(now);
    }
  } else {
    if (now - gLastFrameMs >= cfg::kFrameMs) {
      gLastFrameMs = now;
      const prox::Estimate& e = gProx.get();
      gOrb.frame(now, {e.closeness, e.peerPresent, DEFAULT_COLOUR, gPeerColour});
    }
    if (now - gLastDebugMs >= 250) {
      gLastDebugMs = now;
      drawDebug(gProx.get());
    }
  }
  const uint32_t drawUs = micros() - drawStartUs;
  if (drawUs > gDrawMaxUs) gDrawMaxUs = drawUs;

  const uint32_t telemetryMs = net::wifiUp() ? TELEMETRY_PERIOD_MS : TELEMETRY_SERIAL_PERIOD_MS;
  if (TELEMETRY_PERIOD_MS > 0 && now - gLastTelemetryMs >= telemetryMs) {
    gLastTelemetryMs = now;
    sendTelemetry(now);
  }

  if (now - gLastCsvMs >= 200) {
    gLastCsvMs = now;
    const prox::Estimate& e = gProx.get();
    Serial.printf("%lu,%d,%d,%.1f,%.1f,%.3f,%s,%.1f\n", (unsigned long)now, e.myRssi, e.peerRssi, e.combined,
                  e.smoothedRssi, e.closeness, prox::zoneName(e.zone), e.packetsPerSec);
  }
}
