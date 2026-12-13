#pragma once
// The always-on orb. Each lamp draws its own orb plus the *field* of the
// partner's orb as if it sat just past the touching edge of the screen. Both
// lamps compute the same closeness, so both know where the partner's orb is.
// As the lamps approach, the orbs slide to the shared edge and the metaball
// fields fuse into one blob that spans both screens.
#include <Arduino.h>

namespace ui {

struct OrbInputs {
  float closeness;     // 0..1, from prox::Estimator
  bool peerPresent;
  uint32_t myColour;   // 0xRRGGBB
  uint32_t peerColour;
};

// What the last frame drew, in screen pixels. Sent as telemetry so the host
// viewer can redraw the screen exactly.
struct OrbState {
  float cx = 0, cy = 0;    // my orb's centre
  float radius = 0;        // metaball radius
  float bright = 0;        // 0..1 intensity scale
  float white = 0;         // 0..1 bump-flash whitening
  float presence = 0;      // 0..1, scales the partner's virtual orb
  int dir = 1;             // +1 = touching edge on the right, -1 = left
  bool mutualFlash = false;
  float pcx = 0;           // the partner's orb centre, on this screen's x axis (often off-screen)
  float merge = 0;         // 0..1 progress of hers' orb crossing onto mine's screen
};

class OrbView {
 public:
  // role 0 (hers) leans right, role 1 (mine) leans left. So place hers on the
  // LEFT and mine on the RIGHT when standing them side by side.
  void begin(uint8_t role);
  void frame(uint32_t nowMs, const OrbInputs& in);

  void flash(bool mutual);  // bump feedback
  // MERGE state: hers' orb crosses the seam and settles beside mine's orb on
  // mine's screen. false plays it back. Both lamps animate the same geometry.
  void setMerged(bool merged) { merged_ = merged; }
  const OrbState& state() const { return state_; }

 private:
  void render(const OrbInputs& in, float cx, float pcx, float cy, float radius, float bright, float white);

  uint8_t role_ = 0;
  int dir_ = 1;        // +1 = lean right, -1 = lean left
  float edgeDist_ = 160.0f;  // orb centre's distance from the touching edge (spring state)
  float edgeVel_ = 0.0f;
  float presence_ = 0.0f;    // eased 0..1 version of peerPresent
  uint32_t lastMs_ = 0;
  uint32_t flashMs_ = 0;
  bool flashMutual_ = false;
  bool merged_ = false;
  float mergeT_ = 0.0f;      // linear 0..1 animation progress
  int lastX_ = INT32_MIN, lastY_ = INT32_MIN;
  OrbState state_;
};

}  // namespace ui
