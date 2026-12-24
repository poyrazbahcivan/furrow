// Data shared between tasks. Each item has one writer; readers copy under a short critical section.
#pragma once
#include <atomic>
#include <cstdint>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "furrow/autopilot.hpp"
#include "furrow/mission.hpp"
#include "furrow_protocol.h"

namespace fw {

template <class T>
class Mailbox {
 public:
  void put(const T& v) {
    portENTER_CRITICAL(&mux_);
    v_ = v;
    fresh_ = true;
    portEXIT_CRITICAL(&mux_);
  }
  // Returns true if a new value arrived since the last take().
  bool take(T& out) {
    portENTER_CRITICAL(&mux_);
    const bool f = fresh_;
    out = v_;
    fresh_ = false;
    portEXIT_CRITICAL(&mux_);
    return f;
  }
  T peek() {
    portENTER_CRITICAL(&mux_);
    T v = v_;
    portEXIT_CRITICAL(&mux_);
    return v;
  }

 private:
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  T v_{};
  bool fresh_ = false;
};

struct RadarFrame {
  double t = 0;
  int n = 0;
  furrow::RadarTarget tg[16];
};

struct SafetyView {
  fp_safety_msg_t msg{};
  uint32_t rxMs = 0;  // millis() of the last valid frame
  bool valid = false;
};

struct Telemetry {
  double t = 0;
  furrow::AutopilotOutput out;
  furrow::Pose2 pose;
  double sigma = 0, speed = 0, wheelAngle = 0, pedalPos = 0;
  double loopUs = 0, loopMaxUs = 0;
  uint32_t gnssFix = 0, gnssSats = 0;
  double gnssSigma = 0;
  SafetyView safety;
  int tracks = 0;
  double pathLength = 0;
};

enum class Command : uint8_t { None, Start, Pause, Resume, Abort };

struct Shared {
  Mailbox<furrow::GnssSample> gnss;
  Mailbox<RadarFrame> radar;
  Mailbox<SafetyView> safety;
  Mailbox<Telemetry> telemetry;
  std::atomic<uint8_t> command{0};
  // Control-loop liveness: the link task only emits a heartbeat when this advanced, so a stalled
  // control loop stops the machine through the safety MCU's 100 ms heartbeat timeout.
  std::atomic<uint32_t> controlCycles{0};
  // Latest requests for the safety MCU (written by the control task).
  std::atomic<bool> reqMotion{false}, reqBlades{false}, reqStop{false};
  std::atomic<uint8_t> mode{0};
  // Mission hand-over: network task allocates and validates, control task adopts when Idle.
  std::atomic<furrow::Mission*> pendingMission{nullptr};
  std::atomic<bool> missionLoaded{false};
  std::atomic<double> originLat{0}, originLon{0}, originH{0};
  std::atomic<bool> originSet{false};
  std::atomic<uint32_t> originVersion{0};
  // GNSS status for telemetry
  std::atomic<uint32_t> gnssSats{0};
};

extern Shared g;

}  // namespace fw
