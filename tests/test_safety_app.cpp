// Safety MCU firmware logic, hardware-free: link handling, remote authentication, timeouts,
// debouncing, tilt math and the SX1262 command stream.
#include <cmath>
#include <cstring>
#include <random>
#include <vector>

#include "check.hpp"
extern "C" {
#include "remote_app.h"
#include "safety_app.h"
#include "sx1262.h"
#include "tilt.h"
}

static const uint8_t kKey[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const uint32_t kRemoteId = 0xBEEF0001u;

struct Rig {
  sa_t sa;
  sa_pins_t pins{};
  uint32_t now = 0;
  uint16_t appSeq = 0;
  uint32_t remoteCtr = 0;
  bool appMotion = false, appBlades = false, appAlive = true, appFrozen = false;
  bool remoteAlive = true, rEstop = false, rArm = false, rDeadman = false;
  bool weldA = false, weldB = false;  // simulated welded switch contacts
  Rig() {
    sa_init(&sa, kKey, kRemoteId);
    pins.estop_a_closed = true;
    pins.estop_b_pressed = false;
    pins.supply_mv = 12800;
    pins.tilt_valid = true;
  }
  void sendApp() {
    fp_app_msg_t m{};
    m.seq = appFrozen ? 7 : ++appSeq;
    m.req_motion = appMotion;
    m.req_blades = appBlades;
    uint8_t f[FP_MAX_FRAME];
    const size_t n = fp_encode_app(&m, f);
    for (size_t i = 0; i < n; ++i) sa_on_uart_byte(&sa, f[i], now);
  }
  bool sendRemote(uint32_t ctr, const uint8_t* key = kKey, uint32_t id = kRemoteId) {
    fp_remote_msg_t m{};
    m.remote_id = id;
    m.counter = ctr;
    m.estop = rEstop;
    m.arm = rArm;
    m.deadman = rDeadman;
    uint8_t f[FP_MAX_FRAME];
    const size_t n = fp_encode_remote(&m, key, f);
    return sa_on_lora_packet(&sa, f, n, now);
  }
  // Advance ms milliseconds at 1 kHz; app frames at 50 Hz, remote at 10 Hz. Drive-switch feedback
  // follows the command one tick later (healthy hardware).
  const fs_outputs_t* run(int ms) {
    const fs_outputs_t* o = nullptr;
    for (int i = 0; i < ms; ++i) {
      ++now;
      if (appAlive && now % 20 == 0) sendApp();
      if (remoteAlive && now % 100 == 0) sendRemote(++remoteCtr);
      o = sa_step(&sa, &pins, now);
      // Series switches: mid node live if A conducts; rail live if A and B conduct.
      const bool a = o->drive_a || weldA, b = o->drive_b || weldB;
      pins.fb_drive_a = a;
      pins.fb_drive_b = a && b;
    }
    return o;
  }
  void pressReset() {
    pins.reset_pressed = true;
    run(20);
    pins.reset_pressed = false;
    run(20);
  }
};

TEST(boot_arm_and_motion) {
  Rig r;
  const fs_outputs_t* o = r.run(300);
  CHECK(o->state == FS_SAFE);
  CHECK(!o->drive_a && !o->pedal_hold && !o->pto);
  r.pressReset();
  CHECK(r.sa.out.state == FS_ARMED);
  r.appMotion = r.appBlades = true;
  o = r.run(1000);
  CHECK(!o->pedal_hold);  // still inside the 2 s start warning
  CHECK(o->beeper);
  o = r.run(1100);
  CHECK(o->pedal_hold && o->pto && o->seat_emulate && o->drive_a && o->drive_b);
  CHECK(!o->beeper);
}

TEST(remote_link_loss_stops_within_timeout) {
  Rig r;
  r.run(300);
  r.pressReset();
  r.appMotion = true;
  r.run(2100);
  CHECK(r.sa.out.pedal_hold);
  r.remoteAlive = false;
  int t = 0;
  while (r.sa.out.state == FS_ARMED && t < 2000) {
    r.run(1);
    ++t;
  }
  // Last frame was at most 100 ms before the loss; timeout 300 ms -> stop between 200 and 400 ms.
  CHECK(r.sa.out.state == FS_STOPPED);
  CHECK(t <= 400);
  CHECK(!r.sa.out.pedal_hold && !r.sa.out.pto && !r.sa.out.drive_a);
  CHECK(r.sa.out.causes & FS_C_REMOTE_LINK);
  // Rearm needs the link back AND two acknowledgements (STOPPED -> SAFE -> ARMED).
  r.pressReset();
  CHECK(r.sa.out.state == FS_STOPPED);
  r.remoteAlive = true;
  r.run(200);
  r.pressReset();
  CHECK(r.sa.out.state == FS_SAFE);
  r.pressReset();
  CHECK(r.sa.out.state == FS_ARMED);
}

TEST(remote_estop_and_remote_arm) {
  Rig r;
  r.run(300);
  r.rArm = true;
  r.run(200);
  r.rArm = false;
  r.run(200);
  CHECK(r.sa.out.state == FS_ARMED);
  r.rEstop = true;
  int t = 0;
  while (r.sa.out.state == FS_ARMED && t < 1000) {
    r.run(1);
    ++t;
  }
  CHECK(r.sa.out.state == FS_STOPPED);
  CHECK(t <= 100);  // next 10 Hz frame
  CHECK(r.sa.out.causes & FS_C_ESTOP_REMOTE);
}

TEST(remote_authentication) {
  Rig r;
  r.run(10);
  CHECK(r.sendRemote(5));
  CHECK(!r.sendRemote(5));   // replay
  CHECK(!r.sendRemote(4));   // older counter
  uint8_t wrong[16];
  std::memcpy(wrong, kKey, 16);
  wrong[3] ^= 0x40;
  CHECK(!r.sendRemote(6, wrong));            // wrong key
  CHECK(!r.sendRemote(7, kKey, 0xBEEF0002u)); // valid tag but a different remote
  CHECK(r.sendRemote(8));
  // Every single-bit flip of a valid packet is rejected.
  fp_remote_msg_t m{};
  m.remote_id = kRemoteId;
  m.counter = 1000;
  m.estop = true;
  uint8_t f[FP_MAX_FRAME];
  const size_t n = fp_encode_remote(&m, kKey, f);
  int accepted = 0;
  for (size_t i = 0; i + 1 < n; ++i)
    for (int b = 0; b < 8; ++b) {
      uint8_t g[FP_MAX_FRAME];
      std::memcpy(g, f, n);
      g[i] ^= static_cast<uint8_t>(1 << b);
      accepted += sa_on_lora_packet(&r.sa, g, n, r.now);
    }
  CHECK(accepted == 0);
  // Random packets never crash and never authenticate.
  std::mt19937 rng(11);
  for (int k = 0; k < 20000; ++k) {
    uint8_t g[40];
    const size_t len = 1 + rng() % 40;
    for (size_t i = 0; i < len; ++i) g[i] = static_cast<uint8_t>(rng());
    accepted += sa_on_lora_packet(&r.sa, g, len, r.now);
  }
  CHECK(accepted == 0);
}

TEST(frozen_app_sender_times_out) {
  Rig r;
  r.run(300);
  r.pressReset();
  r.run(2100);
  CHECK(r.sa.out.state == FS_ARMED);
  r.appFrozen = true;  // ESP32 keeps resending one buffer: valid CRC, same sequence number
  r.run(300);
  CHECK(r.sa.out.state == FS_STOPPED);
  CHECK(r.sa.out.causes & FS_C_APP_HEARTBEAT);
}

TEST(estop_channels_and_discrepancy) {
  Rig r;
  r.run(300);
  r.pressReset();
  r.pins.estop_a_closed = false;
  r.pins.estop_b_pressed = true;  // both channels agree: pressed
  r.run(1);
  CHECK(r.sa.out.state == FS_STOPPED);  // no debounce on the stop path
  r.pins.estop_a_closed = true;
  r.pins.estop_b_pressed = false;
  r.run(10);
  // One channel stuck: discrepancy -> FAULT after 50 ms.
  r.pins.estop_b_pressed = true;
  r.run(60);
  CHECK(r.sa.out.state == FS_FAULT);
  r.pins.estop_b_pressed = false;
  r.pressReset();
  CHECK(r.sa.out.state == FS_FAULT);  // latched until power cycle
}

TEST(bumper_debounce_and_tilt_sensor_loss) {
  Rig r;
  r.run(300);
  r.pressReset();
  r.pins.bumper_pressed = true;
  r.run(3);
  r.pins.bumper_pressed = false;
  r.run(3);
  CHECK(r.sa.out.state == FS_ARMED);  // 3 ms bounce ignored
  r.pins.bumper_pressed = true;
  r.run(6);
  CHECK(r.sa.out.state == FS_STOPPED);
  CHECK(r.sa.out.causes & FS_C_BUMPER);
  Rig q;
  q.run(300);
  q.pressReset();
  q.pins.tilt_valid = false;  // accelerometer silent
  q.run(90);
  CHECK(q.sa.out.state == FS_ARMED);
  q.run(20);
  CHECK(q.sa.out.state == FS_STOPPED);
  CHECK(q.sa.out.causes & FS_C_TILT);
}

TEST(status_frame_roundtrip) {
  Rig r;
  r.run(300);
  uint8_t f[FP_MAX_FRAME];
  const size_t n = sa_status_frame(&r.sa, f);
  CHECK(n > 0 && f[n - 1] == 0);
  uint8_t p[FP_MAX_PAYLOAD + 2];
  size_t pn = 0;
  CHECK(fp_decode(f, n - 1, p, &pn) == FP_MSG_SAFETY_TO_APP);
  fp_safety_msg_t m;
  CHECK(fp_parse_safety(p, pn, &m));
  CHECK(m.state == FS_SAFE);
  CHECK(m.supply_mv == 12800);
  CHECK(m.remote_age_ms <= 100);
}

TEST(tilt_integer_math) {
  CHECK(ft_isqrt64(0) == 0);
  CHECK(ft_isqrt64(1) == 1);
  CHECK(ft_isqrt64(99) == 9);
  CHECK(ft_isqrt64(4294836225ull) == 65535);
  CHECK(ft_isqrt64(18446744073709551615ull) == 4294967295u);
  double worst = 0;
  for (int deg10 = 0; deg10 <= 1800; ++deg10) {
    const double a = deg10 * M_PI / 1800.0;
    for (double phi : {0.0, 0.7, 2.1, 4.0}) {
      const int32_t g = 4098;
      const int32_t ax = static_cast<int32_t>(std::lround(g * std::sin(a) * std::cos(phi)));
      const int32_t ay = static_cast<int32_t>(std::lround(g * std::sin(a) * std::sin(phi)));
      const int32_t az = static_cast<int32_t>(std::lround(g * std::cos(a)));
      const double exact = std::atan2(std::hypot(double(ax), double(ay)), double(az)) * 180000.0 / M_PI;
      worst = std::max(worst, std::fabs(ft_tilt_mdeg(ax, ay, az) - exact));
    }
  }
  std::printf("  tilt worst error %.1f mdeg\n", worst);
  CHECK(worst < 200);
}

// SX1262 mock: records every NSS-framed transaction.
struct MockRadio {
  std::vector<std::vector<uint8_t>> tx;
  std::vector<uint8_t> cur;
  bool sel = false;
  std::vector<uint8_t> reply;  // bytes returned for the next read transaction
  size_t ri = 0;
};
static void m_sel(void* c, bool on) {
  auto* m = static_cast<MockRadio*>(c);
  if (on) { m->cur.clear(); m->ri = 0; }
  else m->tx.push_back(m->cur);
  m->sel = on;
}
static uint8_t m_xfer(void* c, uint8_t b) {
  auto* m = static_cast<MockRadio*>(c);
  m->cur.push_back(b);
  // Reply bytes start after the opcode and status bytes.
  if (m->cur.size() > 2 && m->ri < m->reply.size()) return m->reply[m->ri++];
  return 0;
}
static bool m_busy(void*) { return false; }
static void m_delay(void*, uint32_t) {}
static void m_reset(void*, bool) {}

TEST(sx1262_command_stream) {
  CHECK(sx_freq_word(915000000u) == 0x39300000u);  // 915e6 * 2^25 / 32e6
  CHECK(sx_freq_word(868000000u) == 0x36400000u);
  MockRadio m;
  sx_bus_t bus{&m, m_sel, m_xfer, m_busy, m_delay, m_reset};
  sx_config_t c;
  sx_default_config(&c);
  CHECK(sx_init(&bus, &c));
  auto find = [&](uint8_t op) -> const std::vector<uint8_t>* {
    for (auto& t : m.tx) if (!t.empty() && t[0] == op) return &t;
    return nullptr;
  };
  const auto* freq = find(0x86);
  CHECK(freq && freq->size() == 5 && (*freq)[1] == 0x39 && (*freq)[2] == 0x30);
  const auto* mod = find(0x8B);
  CHECK(mod && (*mod)[1] == 7 && (*mod)[2] == 0x06 && (*mod)[3] == 0x01);
  const auto* pkt = find(0x8C);
  CHECK(pkt && (*pkt)[5] == 0x01);  // CRC on
  const auto* sync = find(0x0D);
  CHECK(sync && (*sync)[1] == 0x07 && (*sync)[2] == 0x40 && (*sync)[3] == 0x14 && (*sync)[4] == 0x24);
  CHECK(find(0x8A) && (*find(0x8A))[1] == 0x01);  // LoRa packet type
  // Ordering: standby first, packet type before frequency (datasheet requirement).
  size_t iType = 0, iFreq = 0;
  for (size_t i = 0; i < m.tx.size(); ++i) {
    if (m.tx[i][0] == 0x8A) iType = i;
    if (m.tx[i][0] == 0x86) iFreq = i;
  }
  CHECK(m.tx[0][0] == 0x80);
  CHECK(iType < iFreq);
}

TEST(weld_detection_series_switches) {
  // Healthy arming passes the weld test and closes B after 20 ms.
  Rig h;
  h.run(300);
  h.pressReset();
  CHECK(h.sa.out.state == FS_ARMED);
  CHECK(h.sa.pins.drive_b);
  CHECK(h.sa.weld_faults == 0);
  // B welded: caught at the next arming, before anything can move.
  Rig r;
  r.run(300);
  r.weldB = true;
  r.pins.reset_pressed = true;
  r.run(25);
  CHECK(r.sa.out.state == FS_FAULT);
  CHECK(r.sa.out.causes & FS_F_RELAY_FB);
  CHECK(!r.sa.pins.pedal_hold && !r.sa.pins.pto && !r.sa.pins.drive_a && !r.sa.pins.drive_b);
  // A welded: caught while stopped (mid node live with A open) within the 30 ms tolerance.
  Rig q;
  q.run(300);
  q.weldA = true;
  q.run(40);
  CHECK(q.sa.out.state == FS_FAULT);
}

TEST(remote_firmware_end_to_end) {
  // Frames built by the remote's own logic are accepted by the safety MCU's logic, across a remote
  // power cycle (new epoch), and an old-epoch replay is rejected.
  Rig r;
  r.remoteAlive = false;
  r.run(10);
  ra_t rem;
  ra_init(&rem, kKey, kRemoteId, 41);
  ra_pins_t p{};
  p.estop_nc_low = true;  // released: NC closed, NO open
  for (int i = 0; i < 20; ++i) ra_tick(&rem, &p);
  CHECK(!rem.estop);
  uint8_t f[FP_MAX_FRAME];
  std::vector<std::vector<uint8_t>> captured;
  for (int k = 0; k < 5; ++k) {
    const size_t n = ra_frame(&rem, 3900, f);
    CHECK(n > 0);
    captured.emplace_back(f, f + n);
    CHECK(sa_on_lora_packet(&r.sa, f, n - 1, r.now));  // radio delivers the frame without delimiter
  }
  CHECK(r.sa.remote.battery_pct > 60 && r.sa.remote.battery_pct < 80);
  // Remote reboots: epoch 42, index restarts at 0, counter still increases.
  ra_init(&rem, kKey, kRemoteId, 42);
  for (int i = 0; i < 20; ++i) ra_tick(&rem, &p);
  size_t n = ra_frame(&rem, 3900, f);
  CHECK(sa_on_lora_packet(&r.sa, f, n, r.now));
  for (auto& c : captured) CHECK(!sa_on_lora_packet(&r.sa, c.data(), c.size(), r.now));
  // E-stop channels: pressed, broken NC wire, welded NO contact -> all assert e-stop immediately.
  ra_pins_t q = p;
  q.estop_nc_low = false;
  q.estop_no_low = true;  // pressed
  CHECK(ra_tick(&rem, &q));
  CHECK(rem.estop);
  q.estop_no_low = false;  // NC open but NO also open: broken wire
  ra_tick(&rem, &q);
  CHECK(rem.estop);
  q.estop_nc_low = true;
  q.estop_no_low = true;  // both closed: welded / shorted contact
  ra_tick(&rem, &q);
  CHECK(rem.estop);
  ra_tick(&rem, &p);
  CHECK(!rem.estop);
  // Epoch index exhaustion asks for a new epoch instead of wrapping.
  rem.index = 0x10000u;
  CHECK(ra_frame(&rem, 3900, f) == 0);
  CHECK(rem.need_epoch);
  ra_set_epoch(&rem, 43);
  CHECK(ra_frame(&rem, 3900, f) > 0);
  CHECK(ra_battery_pct(3200) == 0 && ra_battery_pct(4250) == 100 && ra_battery_pct(3750) == 40);
}

RUN_TESTS()

TEST(replay_after_supervisor_restart_rejected) {
  // Before the restart: the remote runs in epoch 3; the supervisor accepts and queues it to persist.
  Rig r;
  r.remoteAlive = false;
  r.run(10);
  r.rArm = true;
  const uint32_t recorded = (3u << 16) | 41u;   // an attacker records this arm frame
  CHECK(r.sendRemote(recorded));
  CHECK(sa_remote_epoch_to_save(&r.sa) == 3);
  sa_remote_epoch_saved(&r.sa);
  CHECK(sa_remote_epoch_to_save(&r.sa) == 0);
  // Restart: RAM is gone, the persisted epoch (3) is restored from flash.
  Rig after;
  after.remoteAlive = false;
  sa_restore_remote_epoch(&after.sa, 3);
  after.rArm = true;
  CHECK(!after.sendRemote(recorded));            // the recorded frame is a replay now
  CHECK(!after.sendRemote((3u << 16) | 900u));   // so is anything else from the old epoch
  after.rArm = false;
  CHECK(after.sendRemote((4u << 16) | 1u));      // the remote, switched off and on, is accepted
  CHECK(sa_remote_epoch_to_save(&after.sa) == 4);
  // Exhausted epoch space accepts nothing until the remote is re-paired.
  Rig full;
  sa_restore_remote_epoch(&full.sa, 0xFFFFu);
  CHECK(!full.sendRemote(0xFFFFFFFEu));
}

TEST(epoch_not_persisted_while_armed) {
  Rig r;
  r.run(10);
  r.sa.fs.state = FS_ARMED;
  CHECK(r.sendRemote((7u << 16) | 1u));
  CHECK(sa_remote_epoch_to_save(&r.sa) == 0);   // a flash write would stall the safety loop
  r.sa.fs.state = FS_SAFE;
  CHECK(sa_remote_epoch_to_save(&r.sa) == 7);
}
