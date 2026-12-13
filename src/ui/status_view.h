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
//   - the last knock, measured per axis (bump::Knock): its size, how much of it
//     was sideways, and a dial drawn as if looking at the screen: a thick arrow
//     for the peak push, a thin line for the first sample, a dot (towards you)
//     or a cross (away) for the part through the screen, and a blue mark where
//     the lamp thinks "up" is and an amber mark on the seam side (D-11: right
//     on hers, left on mine). "seam +" = pushed away from the seam, as a real
//     lamp-on-lamp knock should be
#include <stdint.h>

namespace bump {
struct Knock;
}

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
  float imuHz;          // IMU samples read per second
  float loopGapMs;      // longest loop pass (no IMU reads meanwhile)
  float drawMs;         // longest screen draw
  const bump::Knock* knock;  // the last knock (nullptr = none yet)
  uint32_t knockAgeMs;
  float grav[3];        // the current gravity estimate, IMU frame, g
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
