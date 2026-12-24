// Explicit-state model checking of the safety supervisor (the exact C code the STM32 runs).
//
// Breadth-first search over every reachable supervisor state under an abstracted input alphabet
// (one 10 ms step per transition). Every transition is checked against requirements S1..S13 in
// docs/safety/requirements.md. Relay feedback is an adversarial input (healthy, welded, open) so
// fault detection is covered too. Non-vacuity: ARMED and pedal-hold must be reachable.
#include <cstdio>
#include <cstring>
#include <deque>
#include <unordered_set>

#include "check.hpp"
extern "C" {
#include "furrow_safety.h"
}

namespace {

constexpr uint16_t kDt = 10;

enum Cause { NONE, ESTOP_BOTH, ESTOP_A_ONLY, ESTOP_B_ONLY, BUMPER, REMOTE_ESTOP, LINK, TILT, APP_HB, APP_STOP, UNDERVOLT, NUM_CAUSE };
enum Fb { FB_FOLLOW, FB_WELDED, FB_OPEN, NUM_FB };
enum Ack { ACK_NONE, ACK_RESET, ACK_ARM, NUM_ACK };

struct Input {
  int cause, fb, ack;
  bool motion, blades, deadman;
};

fs_inputs_t concretise(const Input& in, const fs_state_t& s) {
  fs_inputs_t x{};
  x.estop_a = !(in.cause == ESTOP_BOTH || in.cause == ESTOP_A_ONLY);
  x.estop_b = !(in.cause == ESTOP_BOTH || in.cause == ESTOP_B_ONLY);
  x.bumper = in.cause == BUMPER;
  x.remote_estop = in.cause == REMOTE_ESTOP;
  x.remote_hb_age_ms = in.cause == LINK ? 1000 : 20;
  x.tilt_mdeg = in.cause == TILT ? 35000 : 3000;
  x.app_hb_age_ms = in.cause == APP_HB ? 1000 : 10;
  x.app_req_stop = in.cause == APP_STOP;
  x.supply_mv = in.cause == UNDERVOLT ? 9000 : 12800;
  x.reset_btn = in.ack == ACK_RESET;
  x.remote_arm = in.ack == ACK_ARM;
  x.app_req_motion = in.motion;
  x.app_req_blades = in.blades;
  x.remote_deadman = in.deadman;
  // Relay feedback follows the previous command when healthy (relay operate time < 10 ms).
  const bool follow = s.cmd_drive;
  x.fb_drive_a = in.fb == FB_FOLLOW ? follow : in.fb == FB_WELDED;
  x.fb_drive_b = x.fb_drive_a;
  return x;
}

struct Key {
  fs_state_t s;
  bool operator==(const Key& o) const { return std::memcmp(&s, &o.s, sizeof s) == 0; }
};
struct KeyHash {
  size_t operator()(const Key& k) const {
    const auto* b = reinterpret_cast<const unsigned char*>(&k.s);
    size_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < sizeof k.s; ++i) h = (h ^ b[i]) * 1099511628211ULL;
    return h;
  }
};

fs_state_t canonical(fs_state_t s) {
  // Zero the struct padding so memcmp/hash see only meaningful bytes.
  fs_state_t c;
  std::memset(&c, 0, sizeof c);
  c.state = s.state;
  c.causes = s.causes;
  // Exact abstraction: the supervisor only compares these timers against fixed thresholds, so all
  // values beyond (threshold + one step) behave identically, and t_state is read only in INIT
  // (self test) and ARMED (start warning).
  auto clampTo = [](uint16_t v, uint16_t m) { return v > m ? m : v; };
  if (s.state == FS_ARMED) c.t_state_ms = clampTo(s.t_state_ms, 2000 + kDt);
  else if (s.state == FS_INIT) c.t_state_ms = clampTo(s.t_state_ms, 200 + kDt);
  else c.t_state_ms = 0;
  c.t_discrepancy_ms = clampTo(s.t_discrepancy_ms, 50 + kDt);
  c.t_relay_ms = clampTo(s.t_relay_ms, 30 + kDt);
  c.t_undervolt_ms = clampTo(s.t_undervolt_ms, 100 + kDt);
  c.prev_reset = s.prev_reset;
  c.prev_arm = s.prev_arm;
  c.cmd_drive = s.cmd_drive;
  return c;
}

struct Result {
  long states = 0, transitions = 0, violations = 0;
  bool armedReached = false, pedalReached = false, ptoReached = false, faultReached = false;
};

Result explore(bool deadmanRequired) {
  fs_config_t cfg;
  fs_default_config(&cfg);
  cfg.deadman_required = deadmanRequired;
  Result r;
  std::unordered_set<Key, KeyHash> seen;
  std::deque<fs_state_t> q;
  fs_state_t s0;
  std::memset(&s0, 0, sizeof s0);
  fs_init(&s0);
  s0 = canonical(s0);
  seen.insert({s0});
  q.push_back(s0);

  auto violate = [&](const char* req, const fs_state_t& s, const Input& in) {
    if (r.violations++ < 10)
      std::printf("  VIOLATION %s: state=%s cause=%d fb=%d ack=%d motion=%d\n", req, fs_state_name(s.state), in.cause,
                  in.fb, in.ack, in.motion);
  };

  while (!q.empty()) {
    const fs_state_t s = q.front();
    q.pop_front();
    ++r.states;
    for (int cause = 0; cause < NUM_CAUSE; ++cause)
      for (int fb = 0; fb < NUM_FB; ++fb)
        for (int ack = 0; ack < NUM_ACK; ++ack)
          for (int m = 0; m < 8; ++m) {
            const Input in{cause, fb, ack, (m & 1) != 0, (m & 2) != 0, (m & 4) != 0};
            fs_state_t n = s;
            fs_inputs_t x = concretise(in, s);
            fs_outputs_t o;
            fs_step(&n, &cfg, &x, kDt, &o);
            ++r.transitions;
            const bool anyOn = o.drive_a || o.drive_b || o.pedal_hold || o.pto || o.seat_emulate;
            const bool stopCause = cause != NONE && cause != UNDERVOLT;
            // S1-S6: any stop cause removes all energy in the same cycle.
            if (stopCause && anyOn) violate("S1-S6 stop cause leaves outputs on", s, in);
            // S7: sustained undervoltage removes outputs.
            if (n.t_undervolt_ms > cfg.undervolt_ms && anyOn) violate("S7 undervoltage", s, in);
            // S8: outputs only in ARMED.
            if (anyOn && o.state != FS_ARMED) violate("S8 outputs outside ARMED", s, in);
            // S9: no unexpected start-up. ARMED is entered only from SAFE, on an acknowledge edge,
            // with no active cause.
            if (o.state == FS_ARMED && s.state != FS_ARMED) {
              const bool edge = (x.reset_btn && !s.prev_reset) || (x.remote_arm && !s.prev_arm);
              if (s.state != FS_SAFE || !edge || fs_active_causes(&cfg, &x) != 0)
                violate("S9 unexpected start", s, in);
            }
            // S10: dual channel commanded identically; PTO and pedal imply drive and seat.
            if (o.drive_a != o.drive_b) violate("S10 channel mismatch", s, in);
            if (o.pto && !(o.drive_a && o.seat_emulate)) violate("S10 pto without drive", s, in);
            if (o.pedal_hold && !(o.drive_a && o.seat_emulate)) violate("S10 pedal without drive", s, in);
            // S11: FAULT is absorbing and dead.
            if (s.state == FS_FAULT && (o.state != FS_FAULT || anyOn)) violate("S11 fault not absorbing", s, in);
            // S12: motion needs a request, the operator (if configured) and the start warning.
            if (o.pedal_hold && (!in.motion || (deadmanRequired && !in.deadman) || n.t_state_ms < 2000))
              violate("S12 motion without request/warning", s, in);
            if (o.pto && (!in.blades || n.t_state_ms < 2000)) violate("S12 blades without request", s, in);
            // S13: e-stop channel discrepancy and relay feedback faults latch FAULT.
            if (n.t_discrepancy_ms > cfg.discrepancy_ms && o.state != FS_FAULT) violate("S13 discrepancy", s, in);
            if (n.t_relay_ms > cfg.relay_fb_ms && o.state != FS_FAULT) violate("S13 relay feedback", s, in);
            // From STOPPED never straight to ARMED.
            if (s.state == FS_STOPPED && o.state == FS_ARMED) violate("S9 STOPPED->ARMED", s, in);

            r.armedReached |= o.state == FS_ARMED;
            r.pedalReached |= o.pedal_hold;
            r.ptoReached |= o.pto;
            r.faultReached |= o.state == FS_FAULT;
            const fs_state_t c = canonical(n);
            if (seen.insert({c}).second) q.push_back(c);
          }
  }
  return r;
}

}  // namespace

TEST(exhaustive_reachability_default_config) {
  const Result r = explore(false);
  std::printf("  explored %ld states, %ld transitions, %ld violations\n", r.states, r.transitions, r.violations);
  CHECK(r.violations == 0);
  CHECK(r.armedReached);
  CHECK(r.pedalReached);
  CHECK(r.ptoReached);
  CHECK(r.faultReached);
  CHECK(r.states > 1000);
}

TEST(exhaustive_reachability_deadman_required) {
  const Result r = explore(true);
  std::printf("  explored %ld states, %ld transitions, %ld violations\n", r.states, r.transitions, r.violations);
  CHECK(r.violations == 0);
  CHECK(r.pedalReached);
}

TEST(scenario_estop_then_rearm_needs_two_acks) {
  fs_config_t cfg;
  fs_default_config(&cfg);
  fs_state_t s;
  fs_init(&s);
  fs_inputs_t in{};
  in.estop_a = in.estop_b = true;
  in.remote_hb_age_ms = 10;
  in.app_hb_age_ms = 10;
  in.supply_mv = 12800;
  in.reset_btn = false;
  in.remote_arm = false;
  fs_outputs_t o{};
  // Healthy relays: feedback follows the previous command.
  auto step = [&]() { in.fb_drive_a = in.fb_drive_b = o.drive_a; fs_step(&s, &cfg, &in, 10, &o); };
  for (int i = 0; i < 30; ++i) step();
  CHECK(o.state == FS_SAFE);
  in.reset_btn = true;
  step();
  CHECK(o.state == FS_ARMED);
  in.reset_btn = false;
  in.app_req_motion = true;
  for (int i = 0; i < 200; ++i) step();
  CHECK(o.pedal_hold);  // after the 2 s start warning
  in.estop_a = in.estop_b = false;
  step();
  CHECK(o.state == FS_STOPPED && !o.pedal_hold && !o.drive_a && !o.seat_emulate);
  in.estop_a = in.estop_b = true;
  in.reset_btn = true;
  step();
  CHECK(o.state == FS_SAFE);  // acknowledge only
  in.reset_btn = false;
  step();
  in.reset_btn = true;
  step();
  CHECK(o.state == FS_ARMED);
  CHECK(!o.pedal_hold);  // start warning again
}
RUN_TESTS()
