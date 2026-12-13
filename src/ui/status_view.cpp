#include "status_view.h"

#include <M5Unified.h>

#include <cmath>

#include "config.h"
#include "proximity/fsm.h"

namespace ui {
namespace {

// The whole screen is drawn into a sprite, then pushed in one go: no flicker.
// 320x240x16 bit = 150 KB, so it lives in PSRAM.
M5Canvas gCanvas(&M5.Display);

constexpr int kW = cfg::kScreenW;
constexpr uint32_t kGrey = 0x808080, kDim = 0x404040, kWhite = 0xFFFFFF;

uint32_t stateColour(uint8_t s) {
  switch (static_cast<fsm::State>(s)) {
    case fsm::State::Alone: return 0x3A3A3A;
    case fsm::State::Near1: return 0x1D4ED8;  // blue
    case fsm::State::Near2: return 0x0F8A7E;  // teal
    case fsm::State::Touch: return 0xD97706;  // amber
    case fsm::State::Merge: return 0xB0179F;  // magenta
    default: return 0x202020;
  }
}

// Maps v in [lo, hi] onto the bar's x range.
int barX(float v, float lo, float hi, int x0, int x1) {
  float t = (v - lo) / (hi - lo);
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  return x0 + static_cast<int>(t * (x1 - x0) + 0.5f);
}

// A threshold mark: a line through the bar, a little taller than it.
void tick(int x, int y, int h, uint32_t colour) { gCanvas.fillRect(x - 1, y - 4, 2, h + 8, colour); }

}  // namespace

void StatusView::begin() {
  gCanvas.setPsram(true);
  gCanvas.setColorDepth(16);
  ok_ = gCanvas.createSprite(cfg::kScreenW, cfg::kScreenH) != nullptr;
  if (!ok_) Serial.println("# ERROR: status screen sprite allocation failed");
}

void StatusView::frame(uint32_t nowMs, const StatusInputs& in) {
  if (!ok_) return;
  char buf[64];
  auto& c = gCanvas;
  c.fillScreen(TFT_BLACK);

  // --- This lamp's state ---------------------------------------------------
  c.fillRect(0, 0, kW, 62, stateColour(in.state));
  c.setTextColor(kWhite);
  c.setFont(&fonts::FreeSansBold24pt7b);
  c.setTextDatum(middle_left);
  c.drawString(fsm::name(static_cast<fsm::State>(in.state)), 10, 32);

  c.setFont(&fonts::Font2);
  c.setTextDatum(top_right);
  c.drawString(DEVICE_ID, kW - 8, 6);
  if (in.lastTid != 0) snprintf(buf, sizeof(buf), "T%u  %.1f s", (unsigned)in.lastTid, in.inStateMs / 1000.0f);
  else snprintf(buf, sizeof(buf), "%.1f s", in.inStateMs / 1000.0f);
  c.drawString(buf, kW - 8, 38);

  // --- Partner -------------------------------------------------------------
  c.setTextDatum(top_left);
  c.setTextColor(kGrey);
  c.drawString("partner", 10, 68);
  c.fillRect(70, 67, 76, 18, stateColour(in.peerState));
  c.setTextColor(kWhite);
  c.setTextDatum(top_center);
  c.drawString(in.peerState ? fsm::name(static_cast<fsm::State>(in.peerState)) : "--", 108, 68);
  c.setTextDatum(top_left);
  if (std::isnan(in.peerSmoothed)) snprintf(buf, sizeof(buf), "-- dBm");
  else snprintf(buf, sizeof(buf), "%.1f dBm", in.peerSmoothed);
  c.drawString(buf, 154, 68);
  c.setTextDatum(top_right);
  c.setTextColor(kGrey);
  snprintf(buf, sizeof(buf), "%.1f pkt/s", in.packetsPerSec);
  c.drawString(buf, kW - 8, 68);

  // --- Signal --------------------------------------------------------------
  c.drawFastHLine(0, 90, kW, kDim);
  c.setTextDatum(top_left);
  c.drawString("SIGNAL", 10, 96);
  auto raw = [&](int v, const char* who, int x) {
    if (v <= -128) snprintf(buf, sizeof(buf), "%s --", who);
    else snprintf(buf, sizeof(buf), "%s %d", who, v);
    c.drawString(buf, x, 114);
  };
  raw(in.myRssi, "me", 10);
  raw(in.peerRssi, "peer", 70);

  c.setFont(&fonts::Font4);
  c.setTextColor(kWhite);
  c.setTextDatum(top_right);
  if (in.peerPresent) snprintf(buf, sizeof(buf), "%.1f dBm", in.rssi);
  else snprintf(buf, sizeof(buf), "-- dBm");
  c.drawString(buf, kW - 8, 100);

  // Bar from -90 to -40 dBm, marked with room-out/in (blue) and close-out/in (amber).
  const float lo = -90.0f, hi = -40.0f;
  const int bx0 = 10, bx1 = kW - 10, by = 140, bh = 12;
  c.drawRect(bx0, by, bx1 - bx0, bh, kDim);
  if (in.peerPresent) c.fillRect(bx0 + 1, by + 1, barX(in.rssi, lo, hi, bx0, bx1) - bx0 - 1, bh - 2, stateColour(in.state));
  tick(barX(cfg::kRoomExit, lo, hi, bx0, bx1), by, bh, 0x3B82F6);
  tick(barX(cfg::kRoomEnter, lo, hi, bx0, bx1), by, bh, 0x93C5FD);
  tick(barX(cfg::kCloseExit, lo, hi, bx0, bx1), by, bh, 0xD97706);
  tick(barX(cfg::kCloseEnter, lo, hi, bx0, bx1), by, bh, 0xFCD34D);

  // --- Accelerometer -------------------------------------------------------
  c.drawFastHLine(0, 162, kW, kDim);
  c.setFont(&fonts::Font2);
  c.setTextColor(kGrey);
  c.setTextDatum(top_left);
  c.drawString("ACCEL", 10, 168);
  snprintf(buf, sizeof(buf), "x %+.2f  y %+.2f  z %+.2f", in.ax, in.ay, in.az);
  c.drawString(buf, 10, 186);

  const float mag = sqrtf(in.ax * in.ax + in.ay * in.ay + in.az * in.az);
  c.setFont(&fonts::Font4);
  c.setTextColor(kWhite);
  c.setTextDatum(top_right);
  snprintf(buf, sizeof(buf), "%.2f g", mag);
  c.drawString(buf, kW - 8, 168);

  // Jolt bar, 0 to 1 g. The peak is held for 1 s, then falls, so a knock that
  // lasts a few milliseconds is still readable.
  if (in.joltG >= heldJoltG_) {
    heldJoltG_ = in.joltG;
    heldJoltMs_ = nowMs;
  } else if (nowMs - heldJoltMs_ > 1000) {
    heldJoltG_ *= 0.8f;
  }
  const int jy = 208, jh = 10;
  const bool bump = heldJoltG_ >= cfg::kBumpThresholdG;
  c.drawRect(bx0, jy, bx1 - bx0, jh, kDim);
  c.fillRect(bx0 + 1, jy + 1, barX(heldJoltG_, 0, 1, bx0, bx1) - bx0 - 1, jh - 2, bump ? 0xEF4444 : 0x9CA3AF);
  tick(barX(cfg::kBumpThresholdG, 0, 1, bx0, bx1), jy, jh, 0xEF4444);

  c.setFont(&fonts::Font2);
  c.setTextColor(kGrey);
  c.setTextDatum(top_left);
  snprintf(buf, sizeof(buf), "jolt %.2f g", heldJoltG_);
  c.drawString(buf, 10, 222);
  c.setTextDatum(top_right);
  if (in.lastBumpG > 0) snprintf(buf, sizeof(buf), "last bump %.2f g, %.1f s ago", in.lastBumpG, in.bumpAgeMs / 1000.0f);
  else snprintf(buf, sizeof(buf), "no bump yet");
  c.drawString(buf, kW - 8, 222);

  c.pushSprite(0, 0);
}

}  // namespace ui
