#pragma once
// A plain test screen, used instead of the orb while the state machine is
// tuned (STATUS_SCREEN=1, the default). It shows, large enough to read from a
// step away:
//   - this lamp's state, on a band coloured by state, with the rule (T-number)
//     that entered it and the time spent in it
//   - the partner's state, its own smoothed signal (used by the agreement
//     zone) and the packet rate
//   - the smoothed signal in dBm, on a bar marked with the room and close
//     thresholds, plus the raw readings in each direction
//   - the accelerometer: x/y/z and |a| in g, and a jolt bar (peak-held, so a
//     knock stays visible) marked with the bump threshold
#include <stdint.h>

namespace ui {

struct StatusInputs {
  uint8_t state;        // fsm::State
  uint8_t peerState;    // fsm::State, 0 = unknown
  uint8_t lastTid;      // T-number that entered the current state, 0 = none yet
  uint32_t inStateMs;
  bool peerPresent;
  float rssi;           // smoothed, dBm
  float peerSmoothed;   // the partner's own smoothed signal, dBm (NAN = unknown)
  int myRssi, peerRssi; // raw medians in each direction, dBm (-128 = none)
  float packetsPerSec;
  float ax, ay, az;     // g
  float joltG;          // largest jolt since the previous frame
  float lastBumpG;      // peak of the latest bump (0 = none yet)
  uint32_t bumpAgeMs;   // since the latest bump (UINT32_MAX = none yet)
};

class StatusView {
 public:
  void begin();
  void frame(uint32_t nowMs, const StatusInputs& in);

 private:
  float heldJoltG_ = 0.0f;
  uint32_t heldJoltMs_ = 0;
  bool ok_ = false;
};

}  // namespace ui
