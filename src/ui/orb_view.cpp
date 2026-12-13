#include "orb_view.h"

#include <M5Unified.h>

#include <cmath>

#include "config.h"

namespace ui {
namespace {

M5Canvas gSprite(&M5.Display);

inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline float smooth(float t) { return t * t * (3 - 2 * t); }

// Fills the part of the old sprite rect that the new one no longer covers.
void clearUncovered(int ox, int oy, int nx, int ny, int s) {
  if (ox == INT32_MIN) return;
  const int dx = nx - ox, dy = ny - oy;
  if (abs(dx) >= s || abs(dy) >= s) {
    M5.Display.fillRect(ox, oy, s, s, TFT_BLACK);
    return;
  }
  if (dx > 0) M5.Display.fillRect(ox, oy, dx, s, TFT_BLACK);
  if (dx < 0) M5.Display.fillRect(nx + s, oy, -dx, s, TFT_BLACK);
  if (dy > 0) M5.Display.fillRect(ox, oy, s, dy, TFT_BLACK);
  if (dy < 0) M5.Display.fillRect(ox, ny + s, s, -dy, TFT_BLACK);
}

}  // namespace

void OrbView::begin(uint8_t role) {
  role_ = role;
  dir_ = role == 0 ? 1 : -1;
  gSprite.setPsram(false);  // internal RAM: faster to fill and to push
  gSprite.setColorDepth(16);
  if (!gSprite.createSprite(cfg::kOrbSprite, cfg::kOrbSprite)) {
    Serial.println("# ERROR: orb sprite allocation failed");
  }
}

void OrbView::flash(bool mutual) {
  flashMs_ = millis();
  flashMutual_ = mutual;
}

void OrbView::frame(uint32_t nowMs, const OrbInputs& in) {
  const float dt = lastMs_ == 0 ? 0.025f : fminf(0.1f, (nowMs - lastMs_) / 1000.0f);
  lastMs_ = nowMs;

  // Presence fades in/out over ~1 s.
  presence_ += ((in.peerPresent ? 1.0f : 0.0f) - presence_) * (1.0f - expf(-dt / 0.5f));

  // Target: centre of the screen when apart, just inside the edge when touching.
  // A slightly "inside" resting point lets the two fields overlap across the bezel gap.
  const float home = cfg::kScreenW / 2.0f;
  const float touch = cfg::kOrbRadius * 0.4f;
  const float c = in.peerPresent ? in.closeness : 0.0f;
  const float target = home - (home - touch) * smooth(c);

  // Damped spring: noise becomes gentle drift; big changes look like attraction.
  const float k = 18.0f, damping = 7.5f;
  edgeVel_ += (k * (target - edgeDist_) - damping * edgeVel_) * dt;
  edgeDist_ += edgeVel_ * dt;

  const float t = nowMs / 1000.0f;
  const float edgeX = dir_ > 0 ? cfg::kScreenW : 0.0f;
  const float cy = cfg::kOrbCentreY + 5.0f * sinf(t * 1.3f);  // idle bob

  // Merge animation progress, eased.
  const float step = dt * 1000.0f / cfg::kMergeAnimMs;
  mergeT_ = merged_ ? fminf(1.0f, mergeT_ + step) : fmaxf(0.0f, mergeT_ - step);
  const float m = smooth(mergeT_);

  // Both orbs in "seam coordinates": distance into MINE's screen from its
  // touching edge, so hers' screen is at s < -gap. Unmerged, each orb sits
  // edgeDist_ inside its own screen. Merged, the pair sits side by side around
  // kMergeCentre inside mine's screen, hers nearer the seam.
  const float gap = cfg::kBezelGapPx;
  const float kMergeCentre = cfg::kOrbRadius * 1.6f, kMergeOffset = cfg::kOrbRadius * 0.6f;
  const float hersS = -(gap + edgeDist_) + m * ((kMergeCentre - kMergeOffset) + gap + edgeDist_);
  const float mineS = edgeDist_ + m * ((kMergeCentre + kMergeOffset) - edgeDist_);
  const bool iAmMine = role_ == 1;
  const float myS = iAmMine ? mineS : hersS, peerS = iAmMine ? hersS : mineS;
  // Seam coordinate -> this screen's x.
  const float cx = iAmMine ? edgeX - dir_ * myS : edgeX + dir_ * (myS + gap);
  const float pcx = iAmMine ? edgeX - dir_ * peerS : edgeX + dir_ * (peerS + gap);

  // Flash after a bump: a quick swell and whiten, bigger when mutual.
  float white = 0.0f, swell = 0.0f;
  if (flashMs_ != 0) {
    const float ft = (nowMs - flashMs_) / (flashMutual_ ? 900.0f : 400.0f);
    if (ft < 1.0f) {
      const float e = (1.0f - ft) * (1.0f - ft);
      white = e * (flashMutual_ ? 0.8f : 0.35f);
      swell = e * (flashMutual_ ? 0.35f : 0.12f);
    } else {
      flashMs_ = 0;
    }
  }

  const float breathe = 1.0f + 0.04f * sinf(t * 2.1f);
  const float radius = cfg::kOrbRadius * (0.9f + 0.1f * presence_) * breathe * (1.0f + swell);
  const float bright = 0.55f + 0.45f * presence_;
  state_.cx = cx;
  state_.cy = cy;
  state_.radius = radius;
  state_.bright = bright;
  state_.white = white;
  state_.presence = presence_;
  state_.dir = dir_;
  state_.mutualFlash = flashMutual_ && white > 0;
  state_.pcx = pcx;
  state_.merge = m;
  render(in, cx, pcx, cy, radius, bright, white);
}

void OrbView::render(const OrbInputs& in, float cx, float pcx, float cy, float radius, float bright, float white) {
  const int s = cfg::kOrbSprite;
  // The sprite follows my orb but stays on screen, so when my orb leaves (hers
  // during a merge) the glow at the seam is still drawn.
  int sx = static_cast<int>(lroundf(cx)) - s / 2;
  sx = sx < 0 ? 0 : (sx > cfg::kScreenW - s ? cfg::kScreenW - s : sx);
  const int sy = static_cast<int>(lroundf(cy)) - s / 2;

  const float pcy = cy;
  const float pr = radius * presence_;

  const float r2 = radius * radius, pr2 = pr * pr;
  const float mr = ((in.myColour >> 16) & 0xFF), mg = ((in.myColour >> 8) & 0xFF), mb = (in.myColour & 0xFF);
  const float qr = ((in.peerColour >> 16) & 0xFF), qg = ((in.peerColour >> 8) & 0xFF), qb = (in.peerColour & 0xFF);

  auto* buf = static_cast<uint16_t*>(gSprite.getBuffer());
  if (!buf) return;

  for (int y = 0; y < s; y++) {
    const float py = sy + y + 0.5f;
    const float dy1 = py - cy, dy2 = py - pcy;
    for (int x = 0; x < s; x++) {
      const float px = sx + x + 0.5f;
      const float dx1 = px - cx, dx2 = px - pcx;
      const float f1 = r2 / (dx1 * dx1 + dy1 * dy1 + 1.0f);
      const float f2 = pr2 > 0 ? pr2 / (dx2 * dx2 + dy2 * dy2 + 1.0f) : 0.0f;
      const float f = f1 + f2;

      // Field -> intensity: soft glow below the threshold, bright core above it.
      float i = clamp01((f - 0.22f) / 0.78f);
      i = i * i;
      if (f > 1.0f) i = fminf(1.0f, 0.85f + 0.15f * clamp01((f - 1.0f) * 0.5f));
      i *= bright;

      // Colour: mix by each orb's share of the field, so the neck blends both colours.
      const float w = f2 / (f + 1e-6f);
      float r = (mr + (qr - mr) * w) * i;
      float g = (mg + (qg - mg) * w) * i;
      float b = (mb + (qb - mb) * w) * i;
      if (white > 0) {
        const float wi = white * i;
        r += (255 - r) * wi;
        g += (255 - g) * wi;
        b += (255 - b) * wi;
      }
      const uint16_t c565 = ((static_cast<uint16_t>(r) & 0xF8) << 8) | ((static_cast<uint16_t>(g) & 0xFC) << 3) |
                            (static_cast<uint16_t>(b) >> 3);
      buf[y * s + x] = static_cast<uint16_t>((c565 >> 8) | (c565 << 8));  // sprite stores byte-swapped 565
    }
  }

  M5.Display.startWrite();
  clearUncovered(lastX_, lastY_, sx, sy, s);
  gSprite.pushSprite(sx, sy);
  M5.Display.endWrite();
  lastX_ = sx;
  lastY_ = sy;
}

}  // namespace ui
