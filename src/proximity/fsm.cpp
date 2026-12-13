#include "fsm.h"

#include "config.h"

namespace fsm {
namespace {

// Wrap-safe time comparisons (millis() wraps after ~49 days).
inline bool after(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) > 0; }
inline uint32_t ageMs(uint32_t nowMs, uint32_t ms) { return after(ms, nowMs) ? 0 : nowMs - ms; }
inline uint32_t newer(uint32_t a, uint32_t b) { return after(a, b) ? a : b; }
inline uint32_t gap(uint32_t a, uint32_t b) { return after(a, b) ? a - b : b - a; }
inline bool together(State s) { return s == State::Touch || s == State::Merge; }
// Every rule looks at jolts from the last few seconds; older ones are dropped.
constexpr uint32_t kJoltHorizonMs = 60000;

}  // namespace

const char* name(State s) {
  switch (s) {
    case State::Unknown: return "UNKNOWN";
    case State::Alone: return "ALONE";
    case State::Near1: return "NEAR1";
    case State::Near2: return "NEAR2";
    case State::Touch: return "TOUCH";
    case State::Merge: return "MERGE";
  }
  return "?";
}

Params defaultParams() {
  Params p;
  p.roomIn = cfg::kRoomEnter;
  p.roomOut = cfg::kRoomExit;
  p.closeIn = cfg::kCloseEnter;
  p.closeOut = cfg::kCloseExit;
  p.agreeDb = cfg::kCloseAgreeDb;
  p.knockMatchMs = cfg::kBumpMatchWindowMs;
  p.knockFreshMs = cfg::kKnockFreshMs;
  p.joinWindowMs = cfg::kJoinWindowMs;
  p.settleMs = cfg::kTouchSettleMs;
  p.lockoutMs = cfg::kRetouchLockoutMs;
  p.agreeMs = cfg::kPeerAgreeMs;
  p.mergeMs = cfg::kMergeDelayMs;
  p.joltEndsTouch = cfg::kJoltEndsTouch;
  return p;
}

void Machine::track(Jolt& j, uint32_t raw, uint32_t nowMs) {
  if (raw != j.raw) {  // a new jolt
    j.raw = raw;
    j.ms = raw;
    j.live = raw != 0;
    j.used = false;
  }
  if (j.live && ageMs(nowMs, j.ms) > kJoltHorizonMs) j.live = false;
}

void Machine::go(State to, uint8_t id, uint32_t nowMs) {
  last_.from = state_;
  last_.to = to;
  last_.id = id;
  last_.atMs = nowMs;
  if (to == State::Near2 && together(state_)) {
    lockout_ = true;
    lockoutFromMs_ = nowMs;
  }
  state_ = to;
  enteredMs_ = nowMs;
}

bool Machine::closeEnough(const Inputs& in) const {
  // Our own reading clears close-in; or it's within the agreement zone below it
  // and the partner's own reading clears close-in. The two lamps' readings differ
  // by 1-3 dB and update at different moments; this stops one lamp from being
  // left out by a fraction of a dB. Both apply the same rule to the same pair of
  // values, so they decide alike.
  if (in.rssi > p_.closeIn) return true;
  return in.rssi > p_.closeIn - p_.agreeDb && in.peerRssi > p_.closeIn;
}

bool Machine::update(const Inputs& in) {
  const State before = state_;
  const uint32_t now = in.nowMs;
  track(local_, in.localJoltMs, now);
  track(peer_, in.peerJoltMs, now);
  const uint32_t L = local_.ms, P = peer_.ms;

  // T1: silence ends every state.
  if (!in.present) {
    if (state_ != State::Alone) go(State::Alone, 1, now);
    return state_ != before;
  }

  switch (state_) {
    case State::Unknown:  // not used as a local state; treat like ALONE
    case State::Alone:
      go(State::Near1, 2, now);  // T2
      break;

    case State::Near1:
      if (in.rssi > p_.roomIn) go(State::Near2, 3, now);  // T3
      break;

    case State::Near2: {
      if (in.rssi < p_.roomOut) {
        go(State::Near1, 4, now);  // T4
        break;
      }
      // Re-touch lockout: jolts while it lasts (e.g. from pulling the lamps
      // apart, or setting them down) are used up and can never form a knock.
      if (lockout_) {
        if (ageMs(now, lockoutFromMs_) < p_.lockoutMs) {
          local_.used = peer_.used = true;
          break;
        }
        lockout_ = false;
      }
      if (!closeEnough(in)) break;

      // T5: a mutual knock, i.e. both lamps jolted at nearly the same moment, recently.
      const bool mutual = local_.usable() && peer_.usable() && gap(L, P) <= p_.knockMatchMs &&
                          ageMs(now, newer(L, P)) <= p_.knockFreshMs;
      if (mutual) {
        local_.used = peer_.used = true;
        peerConfirmed_ = together(in.peerState);
        go(State::Touch, 5, now);
        break;
      }
      // T6: join. The partner already saw the knock (it needs our jolt too, so
      // it's genuine); we just missed its jolt packet.
      if (in.peerState == State::Touch && local_.usable() && ageMs(now, L) <= p_.joinWindowMs) {
        local_.used = true;
        peerConfirmed_ = true;
        go(State::Touch, 6, now);
      }
      break;
    }

    case State::Touch: {
      if (together(in.peerState)) peerConfirmed_ = true;
      if (in.rssi < p_.closeOut) {
        go(State::Near2, 7, now);  // T7
        break;
      }
      if (p_.joltEndsTouch) {  // T8: nudged or pulled apart, after the settle window
        const uint32_t settled = enteredMs_ + p_.settleMs;
        const bool jl = local_.usable() && after(L, settled);
        const bool jp = peer_.usable() && after(P, settled);
        if (jl || jp) {
          local_.used = peer_.used = true;
          go(State::Near2, 8, now);
          break;
        }
      }
      // T9: the partner must agree.
      if (!peerConfirmed_ && ageMs(now, enteredMs_) >= p_.agreeMs) {
        go(State::Near2, 9, now);
        break;
      }
      if (peerConfirmed_ && !together(in.peerState)) {
        go(State::Near2, 9, now);
        break;
      }
      if (ageMs(now, enteredMs_) >= p_.mergeMs && together(in.peerState)) go(State::Merge, 10, now);  // T10
      break;
    }

    case State::Merge: {
      if (in.rssi < p_.closeOut) {
        go(State::Near2, 11, now);  // T11
        break;
      }
      const bool jl = local_.usable() && after(L, enteredMs_);
      const bool jp = peer_.usable() && after(P, enteredMs_);
      if (jl || jp) {  // T12: jolted apart
        local_.used = peer_.used = true;
        go(State::Near2, 12, now);
        break;
      }
      if (!together(in.peerState)) go(State::Near2, 13, now);  // T13: the partner left
      break;
    }
  }
  return state_ != before;
}

}  // namespace fsm
