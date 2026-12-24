// furrow-hil: hardware-in-the-loop bench for the safety supervisor.
//
// The bench plays the application processor (ESP32-S3) on the supervisor's UART link and checks
// the supervisor's reactions and timing. Two transports, one test plan:
//   furrow-hil --serial /dev/ttyUSB0   real STM32G071 board through a 3.3 V USB-UART at 460800 8N1;
//                                      the operator works the real remote and e-stop when prompted
//   furrow-hil --virtual               the same supervisor C code in-process with a simulated remote
//                                      and healthy switch feedback (runs in CI)
// Report: JSON on stdout. Timing is measured from what the supervisor reports in its 50 Hz status
// frames, so it includes up to one status period; physical output timing needs a logic analyser on
// the switch feedback nodes (see docs/hil-bench.md).
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

extern "C" {
#include "furrow_protocol.h"
#include "safety_app.h"
}

namespace {

struct Status { uint32_t t_ms; fp_safety_msg_t m; };

// ---------------------------------------------------------------- transports
class Link {
 public:
  virtual ~Link() = default;
  virtual void send(const uint8_t* f, size_t n) = 0;
  /// Advance `ms` milliseconds; returns the status frames received meanwhile.
  virtual std::vector<Status> run(uint32_t ms) = 0;
  virtual uint32_t now() const = 0;
  virtual bool isVirtual() const = 0;
  // Operator actions (virtual: simulated; serial: prompt and wait).
  virtual void armRemote() = 0;       // remote alive, reset-and-arm pressed
  virtual void pressEstop(bool) = 0;  // remote e-stop
};

class VirtualLink : public Link {
 public:
  VirtualLink() {
    sa_init(&sa_, kKey, kRemoteId);
    pins_.estop_a_closed = true;
    pins_.supply_mv = 12800;
    pins_.tilt_valid = true;
    fp_rx_init(&rx_);
  }
  void send(const uint8_t* f, size_t n) override { for (size_t i = 0; i < n; ++i) sa_on_uart_byte(&sa_, f[i], now_); }
  std::vector<Status> run(uint32_t ms) override {
    std::vector<Status> out;
    for (uint32_t i = 0; i < ms; ++i) {
      ++now_;
      if (now_ % 100 == 0) sendRemote();
      if (resetHold_ > 0) { pins_.reset_pressed = true; --resetHold_; } else pins_.reset_pressed = false;
      const fs_outputs_t* o = sa_step(&sa_, &pins_, now_);
      pins_.fb_drive_a = o->drive_a;
      pins_.fb_drive_b = o->drive_a && o->drive_b;
      if (now_ % 20 == 0) {
        uint8_t f[FP_MAX_FRAME], p[FP_MAX_PAYLOAD];
        const size_t n = sa_status_frame(&sa_, f);
        for (size_t k = 0; k < n; ++k) {  // through the same byte-stream receiver as the serial path
          size_t pn = 0;
          if (fp_rx_byte(&rx_, f[k], p, &pn) == FP_MSG_SAFETY_TO_APP) {
            Status s{now_, {}};
            if (fp_parse_safety(p, pn, &s.m)) out.push_back(s);
          }
        }
      }
    }
    return out;
  }
  uint32_t now() const override { return now_; }
  bool isVirtual() const override { return true; }
  void armRemote() override { resetHold_ = 30; }
  void pressEstop(bool on) override { estop_ = on; pins_.estop_a_closed = !on; pins_.estop_b_pressed = on; }

 private:
  static constexpr uint8_t kKey[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
  static constexpr uint32_t kRemoteId = 0xBEEF0001u;
  void sendRemote() {
    fp_remote_msg_t m{};
    m.remote_id = kRemoteId; m.counter = ++ctr_; m.estop = estop_;
    uint8_t f[FP_MAX_FRAME];
    const size_t n = fp_encode_remote(&m, kKey, f);
    sa_on_lora_packet(&sa_, f, n, now_);
  }
  sa_t sa_;
  fp_rx_t rx_;
  sa_pins_t pins_{};
  uint32_t now_ = 0, ctr_ = 0;
  int resetHold_ = 0;
  bool estop_ = false;
};

class SerialLink : public Link {
 public:
  explicit SerialLink(const char* dev) {
    fd_ = ::open(dev, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd_ < 0) { std::perror(dev); std::exit(2); }
    termios t{};
    tcgetattr(fd_, &t);
    cfmakeraw(&t);
    cfsetispeed(&t, B460800); cfsetospeed(&t, B460800);
    t.c_cflag |= CLOCAL | CREAD;
    tcsetattr(fd_, TCSANOW, &t);
    fp_rx_init(&rx_);
    t0_ = std::chrono::steady_clock::now();
  }
  ~SerialLink() override { if (fd_ >= 0) ::close(fd_); }
  void send(const uint8_t* f, size_t n) override { if (::write(fd_, f, n) != ssize_t(n)) std::perror("write"); }
  std::vector<Status> run(uint32_t ms) override {
    std::vector<Status> out;
    const uint32_t end = now() + ms;
    while (now() < end) {
      uint8_t buf[256];
      const ssize_t n = ::read(fd_, buf, sizeof buf);
      for (ssize_t i = 0; i < n; ++i) {
        uint8_t p[FP_MAX_PAYLOAD]; size_t pn = 0;
        if (fp_rx_byte(&rx_, buf[i], p, &pn) == FP_MSG_SAFETY_TO_APP) {
          Status s{now(), {}};
          if (fp_parse_safety(p, pn, &s.m)) out.push_back(s);
        }
      }
      if (tick_) tick_();
      std::this_thread::sleep_for(std::chrono::microseconds(500));
    }
    return out;
  }
  uint32_t now() const override {
    return uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0_).count());
  }
  bool isVirtual() const override { return false; }
  void armRemote() override { prompt("Switch the remote on, release every e-stop, then press RESET/ARM on the remote."); }
  void pressEstop(bool on) override { prompt(on ? "Press the remote's e-stop and keep it pressed." : "Release the remote's e-stop."); }
  std::function<void()> tick_;

 private:
  static void prompt(const char* s) { std::fprintf(stderr, "\n>>> %s (the bench keeps running)\n", s); }
  int fd_ = -1;
  fp_rx_t rx_;
  std::chrono::steady_clock::time_point t0_;
};

// ---------------------------------------------------------------- the application side
struct App {
  explicit App(Link& l) : link(l) {}
  Link& link;
  uint16_t seq = 0;
  bool motion = false, alive = true, frozen = false, corrupt = false;
  uint32_t nextSend = 0;
  std::vector<Status> log;
  void pump(uint32_t ms) {
    const uint32_t end = link.now() + ms;
    while (link.now() < end) {
      if (alive && link.now() >= nextSend) {
        nextSend = link.now() + 20;  // 50 Hz, as the ESP32 firmware
        fp_app_msg_t m{};
        m.seq = frozen ? seq : ++seq;
        m.req_motion = motion; m.req_blades = false;
        uint8_t f[FP_MAX_FRAME];
        const size_t n = fp_encode_app(&m, f);
        if (corrupt) f[n / 2] ^= 0x10;
        link.send(f, n);
      }
      auto got = link.run(link.isVirtual() ? 1 : 2);
      log.insert(log.end(), got.begin(), got.end());
    }
  }
  const Status* last() const { return log.empty() ? nullptr : &log.back(); }
  /// Pump until pred(status) or timeout; returns ms waited, or -1.
  long waitFor(const std::function<bool(const fp_safety_msg_t&)>& pred, uint32_t timeoutMs) {
    const uint32_t t0 = link.now();
    log.clear();
    while (link.now() - t0 < timeoutMs) {
      pump(1);
      for (const auto& s : log) if (pred(s.m)) return long(s.t_ms - t0);
      log.clear();
    }
    return -1;
  }
};

constexpr uint8_t kDrive = 1, kPedal = 2;
struct Result { std::string name; bool pass; double value; std::string unit, note; };

}  // namespace

int main(int argc, char** argv) {
  std::unique_ptr<Link> link;
  for (int i = 1; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--virtual")) link = std::make_unique<VirtualLink>();
    else if (!std::strcmp(argv[i], "--serial") && i + 1 < argc) link = std::make_unique<SerialLink>(argv[++i]);
  }
  if (!link) { std::fprintf(stderr, "usage: furrow-hil --virtual | --serial /dev/ttyUSBn\n"); return 2; }
  App app(*link);
  std::vector<Result> res;
  const uint32_t armWait = link->isVirtual() ? 2000 : 60000;

  // 1. Status frames arrive at 50 Hz.
  app.log.clear(); app.pump(2000);
  const double rate = app.log.size() / 2.0;
  res.push_back({"status_rate", rate >= 45 && rate <= 55, rate, "Hz", "supervisor status frames"});

  // 2. Arm with the remote.
  link->armRemote();
  long t = app.waitFor([](const fp_safety_msg_t& m) { return m.state == FS_ARMED; }, armWait);
  res.push_back({"arm", t >= 0, double(t), "ms", "SAFE -> ARMED after reset and arm"});

  // 3. Motion granted after the start warning.
  app.motion = true;
  t = app.waitFor([](const fp_safety_msg_t& m) { return (m.outputs & (kDrive | kPedal)) == (kDrive | kPedal); }, 4000);
  res.push_back({"motion_grant", t >= 1900 && t <= 2600, double(t), "ms", "drive and pedal hold after the 2 s start warning"});

  // 4. Application heartbeat lost: the supervisor must drop motion within its 100 ms timeout.
  app.alive = false;
  t = app.waitFor([](const fp_safety_msg_t& m) { return !(m.outputs & kDrive); }, 1000);
  res.push_back({"app_heartbeat_loss", t >= 0 && t <= 150, double(t), "ms", "budget 100 ms timeout + 20 ms status period + margin"});

  auto rearm = [&]() {
    app.alive = true; app.frozen = false; app.corrupt = false; app.motion = false;
    link->armRemote();  // STOPPED -> SAFE
    app.waitFor([](const fp_safety_msg_t& m) { return m.state == FS_SAFE; }, armWait);
    app.pump(200);
    link->armRemote();  // SAFE -> ARMED
    app.waitFor([](const fp_safety_msg_t& m) { return m.state == FS_ARMED; }, armWait);
    app.motion = true;
    return app.waitFor([](const fp_safety_msg_t& m) { return (m.outputs & kDrive) != 0; }, 4000) >= 0;
  };

  // 5. Frozen sequence number (a hung task resending one frame) counts as a lost heartbeat.
  bool ok = rearm();
  app.frozen = true;
  t = app.waitFor([](const fp_safety_msg_t& m) { return !(m.outputs & kDrive); }, 1000);
  res.push_back({"frozen_sequence", ok && t >= 0 && t <= 150, double(t), "ms", "repeated seq treated as a hang"});

  // 6. Only corrupted frames: none may count as a heartbeat.
  ok = rearm();
  app.corrupt = true;
  t = app.waitFor([](const fp_safety_msg_t& m) { return !(m.outputs & kDrive); }, 1000);
  res.push_back({"corrupted_frames", ok && t >= 0 && t <= 150, double(t), "ms", "CRC failures never refresh the heartbeat"});

  // 7. Remote e-stop.
  ok = rearm();
  link->pressEstop(true);
  t = app.waitFor([](const fp_safety_msg_t& m) { return m.state == FS_STOPPED && (m.causes & (FS_C_ESTOP_REMOTE | FS_C_ESTOP_LOCAL)); },
                  link->isVirtual() ? 1000 : 30000);
  res.push_back({"estop", ok && t >= 0, double(t), "ms", link->isVirtual() ? "e-stop to STOPPED with the cause bit" : "operator-timed; cause bit checked"});
  link->pressEstop(false);

  bool all = true;
  std::printf("{\n  \"transport\": \"%s\",\n  \"tests\": [\n", link->isVirtual() ? "virtual" : "serial");
  for (size_t i = 0; i < res.size(); ++i) {
    const auto& r = res[i];
    all = all && r.pass;
    std::printf("    {\"name\": \"%s\", \"pass\": %s, \"value\": %.0f, \"unit\": \"%s\", \"note\": \"%s\"}%s\n", r.name.c_str(),
                r.pass ? "true" : "false", r.value, r.unit.c_str(), r.note.c_str(), i + 1 < res.size() ? "," : "");
    std::fprintf(stderr, "%s %-20s %6.0f %s\n", r.pass ? "ok  " : "FAIL", r.name.c_str(), r.value, r.unit.c_str());
  }
  std::printf("  ],\n  \"pass\": %s\n}\n", all ? "true" : "false");
  return all ? 0 : 1;
}
