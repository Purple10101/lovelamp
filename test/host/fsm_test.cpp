// Host-side tests for the proximity state machine (src/proximity/fsm.*).
// Plain C++, no device needed. Run with tools/run_host_tests.sh.
//
// Each test drives the machine through a scenario on a simulated 50 ms tick,
// like the firmware's proximity loop, and checks the states and transition
// IDs (T1..T13) against docs/proximity-fsm.md.
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/proximity/fsm.h"

using fsm::State;

// Signal levels, relative to the tuning values in include/config.h, so the
// tests keep working when the thresholds are retuned.
static const fsm::Params kP = fsm::defaultParams();
static const float kTouching = kP.closeIn + 2;                 // above close-in
static const float kHold = (kP.closeIn + kP.closeOut) / 2;     // between close-out and close-in
static const float kBelowClose = kP.closeOut - 1;              // below close-out, still NEAR2
static const float kNear = (kP.roomIn + kP.closeOut) / 2;      // NEAR2, not close
static const float kRoomHold = (kP.roomIn + kP.roomOut) / 2;   // between room-out and room-in
static const float kFar = kP.roomOut - 2;                      // NEAR1
static const float kInZone = kP.closeIn - kP.agreeDb / 2;       // inside the agreement zone, under close-in
static const float kBelowZone = kP.closeIn - kP.agreeDb - 1;    // under the agreement zone, above close-out

static int gFailures = 0, gChecks = 0;
static std::string gTest;

#define CHECK(cond)                                                            \
  do {                                                                         \
    gChecks++;                                                                 \
    if (!(cond)) {                                                             \
      gFailures++;                                                             \
      std::printf("  FAIL [%s] line %d: %s\n", gTest.c_str(), __LINE__, #cond); \
    }                                                                          \
  } while (0)

// A simulated lamp pair, seen from one lamp. Sensor values are set directly;
// tick() advances time and runs the machine.
struct Sim {
  fsm::Machine m;
  fsm::Inputs in;
  std::vector<int> tids;  // transition IDs, in order

  explicit Sim(uint32_t startMs = 1000, fsm::Params p = fsm::defaultParams()) : m(p) {
    in.nowMs = startMs;
    in.present = false;
    in.rssi = -100;
    in.peerState = State::Unknown;
  }
  void tick() {
    in.nowMs += 50;
    if (m.update(in)) tids.push_back(m.last().id);
  }
  void run(uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 50) tick();
  }
  State st() const { return m.state(); }
  int lastTid() const { return tids.empty() ? 0 : tids.back(); }
  // Partner heard at this signal strength, reporting this state.
  void heard(float rssi, State peer) {
    in.present = true;
    in.rssi = rssi;
    in.peerState = peer;
  }
  void silence() { in.present = false; }
  // A jolt on this lamp now, and/or on the partner `peerDelayMs` later
  // (as it would be stamped on our clock).
  void localJolt() { in.localJoltMs = in.nowMs; }
  void peerJolt(int32_t offsetMs = 0) { in.peerJoltMs = in.nowMs + offsetMs; }
  void knock() {
    localJolt();
    peerJolt(-120);
  }
  // Walks the machine up to TOUCH with the partner agreeing.
  void toTouch() {
    heard(kTouching, State::Near2);
    run(200);  // ALONE -> NEAR1 -> NEAR2
    knock();
    tick();
    in.peerState = State::Touch;
    run(100);
  }
};

static void begin(const char* name) {
  gTest = name;
  std::printf("%s\n", name);
}

int main() {
  begin("test signal levels sit in the bands they stand for");
  CHECK(kTouching > kP.closeIn && kHold < kP.closeIn && kHold > kP.closeOut);
  CHECK(kBelowClose < kP.closeOut && kNear < kP.closeOut && kNear > kP.roomIn && kBelowClose > kP.roomIn);
  CHECK(kRoomHold < kP.roomIn && kRoomHold > kP.roomOut && kFar < kP.roomOut);
  CHECK(kInZone < kP.closeIn && kInZone > kP.closeIn - kP.agreeDb && kBelowZone > kP.closeOut);

  begin("boot: stays ALONE with no packets");
  {
    Sim s;
    s.run(5000);
    CHECK(s.st() == State::Alone);
    CHECK(s.tids.empty());
  }

  begin("T2/T3: first packet -> NEAR1; strong enough -> NEAR2");
  {
    Sim s;
    s.heard(kFar, State::Near1);
    s.tick();
    CHECK(s.st() == State::Near1);
    CHECK(s.lastTid() == 2);
    s.run(2000);
    CHECK(s.st() == State::Near1);  // below room-in
    s.in.rssi = kNear;
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 3);
  }

  begin("T4 hysteresis: between room-out and room-in stays NEAR2");
  {
    Sim s;
    s.heard(kNear, State::Near2);
    s.run(200);
    CHECK(s.st() == State::Near2);
    s.in.rssi = kRoomHold;
    s.run(1000);
    CHECK(s.st() == State::Near2);
    s.in.rssi = kFar;
    s.tick();
    CHECK(s.st() == State::Near1);
    CHECK(s.lastTid() == 4);
  }

  begin("close but no knock: stays NEAR2");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(5000);
    CHECK(s.st() == State::Near2);
  }

  begin("close + a jolt on one lamp only: stays NEAR2");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.localJolt();
    s.run(2000);
    CHECK(s.st() == State::Near2);
    s.peerJolt();  // a separate jolt on the partner, 2 s later: not a knock
    s.run(2000);
    CHECK(s.st() == State::Near2);
  }

  begin("T5: mutual knock while close -> TOUCH");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 5);
  }

  begin("T5 guard: a mutual knock while not close does nothing (signal never gets close)");
  {
    Sim s;
    s.heard(kNear, State::Near2);
    s.run(200);
    s.knock();
    s.run(3000);
    CHECK(s.st() == State::Near2);
  }

  begin("T5 guard: jolts 600 ms apart are not a mutual knock");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.localJolt();
    s.peerJolt(600);
    s.run(1000);
    CHECK(s.st() == State::Near2);
  }

  begin("T5 guard: an old knock doesn't count when the lamps come close later");
  {
    Sim s;
    s.heard(kNear, State::Near2);
    s.run(200);
    s.knock();
    s.run(kP.knockFreshMs + 200);
    s.in.rssi = kTouching;
    s.run(1000);
    CHECK(s.st() == State::Near2);
  }

  begin("knock memory: knock on contact, the signal clears close-in 2 s later -> TOUCH");
  {
    Sim s;
    s.heard(kBelowZone, State::Near2);
    s.run(200);
    s.knock();
    s.run(2000);  // the smoothed signal is still catching up
    CHECK(s.st() == State::Near2);
    s.in.rssi = kTouching;
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 5);
  }

  begin("agreement zone: ours just under close-in, the partner's above -> TOUCH");
  {
    Sim s;
    s.heard(kInZone, State::Near2);
    s.in.peerRssi = kTouching;
    s.run(200);
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 5);
  }

  begin("agreement zone guard: both just under close-in -> stays NEAR2");
  {
    Sim s;
    s.heard(kInZone, State::Near2);
    s.in.peerRssi = kInZone;
    s.run(200);
    s.knock();
    s.run(2000);
    CHECK(s.st() == State::Near2);
  }

  begin("agreement zone guard: ours under the zone, however strong the partner's -> stays NEAR2");
  {
    Sim s;
    s.heard(kBelowZone, State::Near2);
    s.in.peerRssi = kTouching + 5;
    s.run(200);
    s.knock();
    s.run(2000);
    CHECK(s.st() == State::Near2);
  }

  begin("agreement zone guard: the partner's signal unknown -> stays NEAR2");
  {
    Sim s;
    s.heard(kInZone, State::Near2);  // peerRssi left at -100: unknown
    s.run(200);
    s.knock();
    s.run(2000);
    CHECK(s.st() == State::Near2);
  }

  begin("T6: join the partner's TOUCH when we jolted recently but missed its jolt");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.localJolt();
    s.run(300);
    s.in.peerState = State::Touch;
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 6);
  }

  begin("T6: join inside the agreement zone, 2.5 s after our jolt");
  {
    Sim s;
    s.heard(kInZone, State::Near2);
    s.in.peerRssi = kTouching;
    s.run(200);
    s.localJolt();
    s.run(2500);
    s.in.peerState = State::Touch;
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 6);
  }

  begin("T6 guard: no join without our own recent jolt");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.in.peerState = State::Touch;
    s.run(1000);
    CHECK(s.st() == State::Near2);
  }

  begin("T9: the partner never confirms TOUCH -> back to NEAR2 after 1.5 s");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    s.run(1400);
    CHECK(s.st() == State::Touch);
    s.run(200);
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 9);
  }

  begin("T10: 3 s in TOUCH with the partner agreeing -> MERGE");
  {
    Sim s;
    s.toTouch();
    CHECK(s.st() == State::Touch);
    s.run(2700);
    CHECK(s.st() == State::Touch);
    s.run(300);
    CHECK(s.st() == State::Merge);
    CHECK(s.lastTid() == 10);
  }

  begin("T9 after confirming: the partner drops out of TOUCH -> NEAR2");
  {
    Sim s;
    s.toTouch();
    s.run(1000);
    s.in.peerState = State::Near2;
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 9);
  }

  begin("T7: signal falls below close-out -> NEAR2");
  {
    Sim s;
    s.toTouch();
    s.in.rssi = kHold;  // between close-out and close-in: hold
    s.run(500);
    CHECK(s.st() == State::Touch);
    s.in.rssi = kBelowClose;
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 7);
  }

  begin("T8: a jolt inside the 1 s settle window is ignored; after it, ends TOUCH");
  {
    Sim s;
    s.toTouch();
    s.localJolt();  // ~150 ms after entry: ring-down
    s.run(500);
    CHECK(s.st() == State::Touch);
    s.run(600);  // now past the settle window
    s.peerJolt();
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 8);
  }

  begin("T8 off (kJoltEndsTouch = false): a jolt doesn't end TOUCH, MERGE still follows");
  {
    fsm::Params p = fsm::defaultParams();
    p.joltEndsTouch = false;
    Sim s(1000, p);
    s.toTouch();
    s.run(1500);
    s.localJolt();
    s.run(500);
    CHECK(s.st() == State::Touch);
    s.run(1200);
    CHECK(s.st() == State::Merge);
  }

  begin("T11: MERGE, signal drops -> NEAR2");
  {
    Sim s;
    s.toTouch();
    s.run(3100);
    CHECK(s.st() == State::Merge);
    s.in.peerState = State::Merge;
    s.in.rssi = kBelowClose;
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 11);
  }

  begin("T12: MERGE, a jolt -> NEAR2");
  {
    Sim s;
    s.toTouch();
    s.run(3100);
    s.in.peerState = State::Merge;
    s.run(1000);
    CHECK(s.st() == State::Merge);
    s.localJolt();
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 12);
  }

  begin("T13: MERGE, the partner leaves -> NEAR2");
  {
    Sim s;
    s.toTouch();
    s.run(3100);
    s.in.peerState = State::Near2;
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 13);
  }

  begin("lockout: a 'knock' from pulling apart doesn't re-touch; a real knock 1 s later does");
  {
    Sim s;
    s.toTouch();
    s.run(3100);
    s.in.peerState = State::Merge;
    s.tick();
    s.knock();  // pulling apart jolts both lamps
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 12);
    s.in.peerState = State::Near2;
    s.run(300);
    s.knock();  // setting them down, still inside the lockout
    s.run(500);
    CHECK(s.st() == State::Near2);
    s.run(500);  // lockout over
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 5);
  }

  begin("each jolt counts once: the knock that entered TOUCH can't re-enter it");
  {
    Sim s;
    s.heard(kTouching, State::Near2);
    s.run(200);
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    s.run(1600);  // partner never confirms -> T9 back to NEAR2
    CHECK(s.st() == State::Near2);
    s.run(1500);  // past the lockout: the old knock must not re-trigger
    CHECK(s.st() == State::Near2);
  }

  begin("T1: silence from MERGE -> ALONE; heard again -> NEAR1");
  {
    Sim s;
    s.toTouch();
    s.run(3100);
    s.in.peerState = State::Merge;
    s.tick();
    CHECK(s.st() == State::Merge);
    s.silence();
    s.tick();
    CHECK(s.st() == State::Alone);
    CHECK(s.lastTid() == 1);
    s.heard(kTouching, State::Near2);
    s.tick();
    CHECK(s.st() == State::Near1);
  }

  begin("millis() wrap: the whole sequence works across the 32-bit rollover");
  {
    Sim s(0xFFFFFF00u);
    s.toTouch();
    CHECK(s.st() == State::Touch);
    s.run(3100);
    CHECK(s.st() == State::Merge);
    s.in.peerState = State::Merge;
    s.run(1500);
    s.localJolt();
    s.tick();
    CHECK(s.st() == State::Near2);
    CHECK(s.lastTid() == 12);
  }

  begin("long uptime: a knock still works 25 days after the last one");
  {
    Sim s;
    s.toTouch();
    s.in.peerState = State::Near2;
    s.tick();  // T9: back to NEAR2, the knock is used up
    CHECK(s.st() == State::Near2);
    s.run(25u * 24 * 3600 * 1000);  // 25 days, past the 2^31 ms comparison horizon
    CHECK(s.st() == State::Near2);
    s.knock();
    s.tick();
    CHECK(s.st() == State::Touch);
    CHECK(s.lastTid() == 5);
  }

  std::printf("\n%d checks, %d failed\n", gChecks, gFailures);
  return gFailures == 0 ? 0 : 1;
}
