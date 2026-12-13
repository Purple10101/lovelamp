#pragma once
// The proximity state machine (docs/proximity-fsm.md, IDEAS.md D-16):
//
//   ALONE -> NEAR1 -> NEAR2 -> TOUCH -> MERGE
//
// Pure logic: no Arduino, BLE or IMU calls, so it can be unit-tested off the
// device. The caller turns sensor readings into an Inputs snapshot each tick
// (~20 Hz) and acts on the transitions this reports.
//
// Transition IDs (T1..T13) match the spec and the diagram, and are sent to
// the viewer so each state change can be traced to the rule that made it.
#include <stdint.h>

namespace fsm {

// Numbered like the spec (S1..S5). 0 means "unknown" (e.g. the partner hasn't
// told us its state yet). The value goes over the air, so don't renumber.
enum class State : uint8_t { Unknown = 0, Alone = 1, Near1 = 2, Near2 = 3, Touch = 4, Merge = 5 };
const char* name(State s);

struct Inputs {
  uint32_t nowMs = 0;
  bool present = false;       // a partner packet within the silence timeout
  float rssi = -100.0f;       // smoothed signal strength, dBm (meaningful when present)
  float peerRssi = -100.0f;   // the partner's own smoothed signal, from its advert (-100 = unknown)
  uint32_t localJoltMs = 0;   // time of this lamp's latest jolt (0 = never)
  uint32_t peerJoltMs = 0;    // time of the partner's latest jolt, on OUR clock (0 = never)
  State peerState = State::Unknown;
};

struct Transition {
  State from = State::Unknown;
  State to = State::Unknown;
  uint8_t id = 0;  // T-number from the spec
  uint32_t atMs = 0;
};

// Tuning. Defaults come from include/config.h via the .cpp, so they can be
// overridden in one place; tests can pass their own.
struct Params {
  float roomIn, roomOut;    // NEAR1 <-> NEAR2, dBm
  float closeIn, closeOut;  // TOUCH guard / exit, dBm
  float agreeDb;            // agreement zone: down to closeIn - agreeDb counts as close if the partner is above closeIn
  uint32_t knockMatchMs;    // both jolts within this of each other = mutual knock
  uint32_t knockFreshMs;    // ...and the newer of the two no older than this (the knock is remembered
                            // this long, so the slow smoothed signal can catch up after contact)
  uint32_t joinWindowMs;    // T6: our jolt this recent lets us join the partner's TOUCH
  uint32_t settleMs;        // jolts this soon after entering TOUCH are ignored
  uint32_t lockoutMs;       // knocks ignored this long after leaving TOUCH/MERGE
  uint32_t agreeMs;         // T9: the partner must confirm TOUCH within this
  uint32_t mergeMs;         // T10: time in TOUCH before MERGE
  bool joltEndsTouch;       // T8 on/off
};
Params defaultParams();

class Machine {
 public:
  explicit Machine(const Params& p = defaultParams()) : p_(p) {}

  // Runs one tick. Returns true if the state changed; see last().
  bool update(const Inputs& in);

  State state() const { return state_; }
  uint32_t enteredMs() const { return enteredMs_; }
  const Transition& last() const { return last_; }
  const Params& params() const { return p_; }

 private:
  // The latest jolt on one lamp, as the machine sees it. The caller hands in
  // only a raw timestamp, which may be weeks old; comparing such a timestamp
  // with wrap-safe maths goes wrong once it is 2^31 ms (~24.8 days) old (it
  // looks like the future). So the machine notes each new jolt when it first
  // appears and forgets it after a minute, while its time is still comparable.
  struct Jolt {
    uint32_t raw = 0;   // last raw timestamp seen (change = a new jolt)
    uint32_t ms = 0;    // when it happened
    bool live = false;  // recent enough to matter
    bool used = false;  // already caused a transition: each jolt counts once
    bool usable() const { return live && !used; }
  };
  static void track(Jolt& j, uint32_t raw, uint32_t nowMs);

  void go(State to, uint8_t id, uint32_t nowMs);
  // The signal guard for entering TOUCH (T5, T6), with the agreement zone.
  bool closeEnough(const Inputs& in) const;

  Params p_;
  State state_ = State::Alone;
  uint32_t enteredMs_ = 0;
  Jolt local_, peer_;
  // Re-touch lockout. A flag plus a start time, not an "until" time: an
  // "until" of 0 would compare as in the future once millis() passes 2^31
  // (~24.8 days of uptime), locking touches out for good.
  bool lockout_ = false;
  uint32_t lockoutFromMs_ = 0;
  bool peerConfirmed_ = false;   // the partner reported TOUCH/MERGE since we entered TOUCH
  Transition last_;
};

}  // namespace fsm
