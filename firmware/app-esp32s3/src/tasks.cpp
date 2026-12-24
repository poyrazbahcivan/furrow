// FreeRTOS tasks. Core 1: imu (1 kHz), control (100 Hz), link (500 Hz poll). Core 0: gnss, radar, net.
#include "tasks.hpp"

#include <Arduino.h>
#include <driver/uart.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

#include <cmath>
#include <cstring>

#include "board.hpp"
#include "drivers.hpp"
#include "furrow/geodesy.hpp"
#include "furrow/mmwave.hpp"
#include "furrow/nmea.hpp"
#include "furrow_safety.h"
#include "shared.hpp"

namespace fw {

Shared g;

static double nowS() { return esp_timer_get_time() * 1e-6; }

static void uartOpen(int port, int tx, int rx, int baud) {
  uart_config_t c = {};
  c.baud_rate = baud;
  c.data_bits = UART_DATA_8_BITS;
  c.parity = UART_PARITY_DISABLE;
  c.stop_bits = UART_STOP_BITS_1;
  c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  c.source_clk = UART_SCLK_DEFAULT;
  uart_driver_install(static_cast<uart_port_t>(port), 4096, 1024, 0, nullptr, 0);
  uart_param_config(static_cast<uart_port_t>(port), &c);
  uart_set_pin(static_cast<uart_port_t>(port), tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
}

// ------------------------------------------------------------------ IMU sampler, 1 kHz
static portMUX_TYPE g_imuMux = portMUX_INITIALIZER_UNLOCKED;
static double g_gyroSum = 0;
static int g_gyroN = 0;

static void imuTask(void*) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    float w;
    if (imuReadGyroZ(&w)) {
      portENTER_CRITICAL(&g_imuMux);
      g_gyroSum += w;
      ++g_gyroN;
      portEXIT_CRITICAL(&g_imuMux);
    }
    vTaskDelayUntil(&last, 1);
  }
}

static bool takeGyroMean(double* w) {
  portENTER_CRITICAL(&g_imuMux);
  const int n = g_gyroN;
  const double s = g_gyroSum;
  g_gyroSum = 0;
  g_gyroN = 0;
  portEXIT_CRITICAL(&g_imuMux);
  if (n == 0) return false;
  *w = s / n;
  return true;
}

// ------------------------------------------------------------------ GNSS (UM982 NMEA)
static void gnssTask(void*) {
  uartOpen(board::kGnssUart, board::kGnssTx, board::kGnssRx, board::kGnssBaud);
  // UM982: GGA + GST + THS at 10 Hz on this port (Unicore ASCII commands, saved with SAVECONFIG at install).
  static const char* kInit[] = {"GNGGA COM1 0.1\r\n", "GNGST COM1 0.1\r\n", "GNTHS COM1 0.1\r\n"};
  for (const char* c : kInit) uart_write_bytes(static_cast<uart_port_t>(board::kGnssUart), c, strlen(c));
  furrow::NmeaParser parser;
  furrow::LocalFrame frame({0, 0, 0});
  bool frameReady = false;
  uint32_t originVersion = 0;
  constexpr double kLatency = 0.08;  // s, GGA epoch to UART end (measured on the bench, see docs/validation)
  uint8_t buf[256];
  for (;;) {
    const int n = uart_read_bytes(static_cast<uart_port_t>(board::kGnssUart), buf, sizeof buf, pdMS_TO_TICKS(20));
    for (int i = 0; i < n; ++i) {
      const furrow::NmeaSentence s = parser.feed(static_cast<char>(buf[i]));
      if (s != furrow::NmeaSentence::Gga) continue;
      const furrow::NmeaFix& f = parser.fix();
      g.gnssSats = f.satellites;
      if (!f.ggaValid) continue;
      if (g.originSet && (!frameReady || originVersion != g.originVersion.load())) {
        // A new mission may carry a new local origin: rebuild the ENU frame.
        originVersion = g.originVersion.load();
        frame = furrow::LocalFrame({g.originLat.load(), g.originLon.load(), g.originH.load()});
        frameReady = true;
      }
      if (!frameReady) continue;
      double e, no, u;
      frame.toEnu({f.latDeg, f.lonDeg, f.altM}, e, no, u);
      furrow::GnssSample gs;
      gs.tMeas = nowS() - kLatency;
      gs.e = e;
      gs.n = no;
      gs.fix = f.quality == 4 ? furrow::GnssFix::Fixed : f.quality == 5 ? furrow::GnssFix::Float : furrow::GnssFix::Single;
      gs.sigma = f.gstValid ? std::sqrt(0.5 * (f.sigmaLatM * f.sigmaLatM + f.sigmaLonM * f.sigmaLonM)) : 2.0;
      if (f.headingValid) {
        gs.hasHeading = true;
        gs.heading = (90.0 - f.headingDeg) * M_PI / 180.0;  // true heading (CW from N) -> ENU yaw
        gs.headingSigma = 0.005;                             // ~0.3 deg at a 1 m antenna baseline
      }
      g.gnss.put(gs);
    }
  }
}

// ------------------------------------------------------------------ Radar (IWR6843AOP)
// One UART serves both radar ports: at boot TX sends the chirp configuration to the CLI port at
// 115200, then the UART switches to 921600 and RX listens to the data port.
static const char* const kRadarCfg[] = {
    "sensorStop", "flushCfg", "dfeDataOutputMode 1", "channelCfg 15 7 0", "adcCfg 2 1", "adcbufCfg -1 0 1 1 1",
    // 60.0 GHz start, 100 MHz/us slope, 224 samples at 10 Msps -> 2.24 GHz sweep: 6.7 cm range
    // resolution, 15 m max range (IF limited), enough for a 2 m stop distance at 1.8 m/s.
    "profileCfg 0 60 7 7 30 0 0 100 1 224 10000 0 0 30", "chirpCfg 0 0 0 0 0 0 0 1", "chirpCfg 1 1 0 0 0 0 0 4",
    "chirpCfg 2 2 0 0 0 0 0 2", "frameCfg 0 2 32 0 50 1 0",  // 20 Hz frames
    "lowPower 0 0", "guiMonitor -1 1 0 0 0 0 0", "cfarCfg -1 0 2 8 4 3 0 15 1", "cfarCfg -1 1 0 4 2 3 1 15 1",
    "multiObjBeamForming -1 1 0.5", "clutterRemoval -1 1", "calibDcRangeSig -1 0 -5 8 256",
    "aoaFovCfg -1 -55 55 -20 20", "cfarFovCfg -1 0 0.25 12.0", "cfarFovCfg -1 1 -3 3", "sensorStart"};

static void radarTask(void*) {
  uartOpen(board::kRadarUart, board::kRadarTx, board::kRadarRx, 115200);
  vTaskDelay(pdMS_TO_TICKS(1500));  // radar boot
  for (const char* line : kRadarCfg) {
    uart_write_bytes(static_cast<uart_port_t>(board::kRadarUart), line, strlen(line));
    uart_write_bytes(static_cast<uart_port_t>(board::kRadarUart), "\n", 1);
    vTaskDelay(pdMS_TO_TICKS(30));
  }
  uart_set_baudrate(static_cast<uart_port_t>(board::kRadarUart), board::kRadarBaud);
  furrow::MmwaveParser parser;
  uint8_t buf[512];
  for (;;) {
    const int n = uart_read_bytes(static_cast<uart_port_t>(board::kRadarUart), buf, sizeof buf, pdMS_TO_TICKS(20));
    for (int i = 0; i < n; ++i) {
      if (!parser.feed(buf[i])) continue;
      RadarFrame f;
      f.t = nowS();
      for (int k = 0; k < parser.count() && f.n < 16; ++k) {
        const auto& p = parser.points()[k];
        if (p.z < -0.3f || p.z > 1.5f) continue;  // ground returns and overhead branches
        f.tg[f.n].range = std::hypot(p.x, p.y);
        f.tg[f.n].bearing = std::atan2(p.y, p.x);
        ++f.n;
      }
      g.radar.put(f);
    }
  }
}

// ------------------------------------------------------------------ Safety link
static void linkTask(void*) {
  uartOpen(board::kLinkUart, board::kLinkTx, board::kLinkRx, board::kLinkBaud);
  fp_rx_t rx;
  fp_rx_init(&rx);
  uint16_t seq = 0;
  uint32_t lastCycles = 0;
  TickType_t lastTx = xTaskGetTickCount();
  uint8_t buf[128];
  for (;;) {
    const int n = uart_read_bytes(static_cast<uart_port_t>(board::kLinkUart), buf, sizeof buf, pdMS_TO_TICKS(2));
    for (int i = 0; i < n; ++i) {
      uint8_t payload[FP_MAX_PAYLOAD + 2];
      size_t pn = 0;
      if (fp_rx_byte(&rx, buf[i], payload, &pn) != FP_MSG_SAFETY_TO_APP) continue;
      SafetyView v;
      if (fp_parse_safety(payload, pn, &v.msg)) {
        v.rxMs = millis();
        v.valid = true;
        g.safety.put(v);
      }
    }
    if (xTaskGetTickCount() - lastTx >= pdMS_TO_TICKS(20)) {  // 50 Hz
      lastTx = xTaskGetTickCount();
      const uint32_t cycles = g.controlCycles.load();
      if (cycles == lastCycles) continue;  // control loop stalled: withhold the heartbeat
      lastCycles = cycles;
      fp_app_msg_t m = {};
      m.seq = ++seq;
      m.req_motion = g.reqMotion;
      m.req_blades = g.reqBlades;
      m.req_stop = g.reqStop;
      m.app_mode = g.mode;
      uint8_t frame[FP_MAX_FRAME];
      const size_t len = fp_encode_app(&m, frame);
      uart_write_bytes(static_cast<uart_port_t>(board::kLinkUart), frame, len);
    }
  }
}

// ------------------------------------------------------------------ Control, 100 Hz
static void controlTask(void*) {
  esp_task_wdt_add(nullptr);
  static furrow::Autopilot ap;  // static: lives in .bss, not on the task stack
  furrow::Mission* mission = nullptr;
  TickType_t last = xTaskGetTickCount();
  double loopMax = 0;
  int telemDiv = 0;
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(10));
    esp_task_wdt_reset();
    const int64_t t0 = esp_timer_get_time();
    const double t = t0 * 1e-6;

    // Mission hand-over (only while Idle/Done).
    if (furrow::Mission* m = g.pendingMission.exchange(nullptr)) {
      if (ap.mode() == furrow::Mode::Idle || ap.mode() == furrow::Mode::Done) {
        delete mission;
        mission = m;
        ap.setMission(&mission->path, &mission->fence);
        g.missionLoaded = true;
      } else {
        delete m;
      }
    }
    switch (static_cast<Command>(g.command.exchange(0))) {
      case Command::Start: if (mission) ap.start(); break;
      case Command::Pause: ap.pause(); break;
      case Command::Resume: ap.resume(); break;
      case Command::Abort: ap.abort(); break;
      default: break;
    }

    // Sensors.
    double w;
    if (takeGyroMean(&w)) ap.onImu(t, w);
    const double v = odomSpeed();
    ap.onWheelSpeed(t, v);
    furrow::GnssSample gs;
    if (g.gnss.take(gs)) ap.onGnss(gs);
    RadarFrame rf;
    if (g.radar.take(rf)) ap.onRadar(rf.t, rf.tg, rf.n);
    SafetyView sv = g.safety.peek();
    const bool linkFresh = sv.valid && millis() - sv.rxMs < 100;
    furrow::SafetyStatus ss;
    ss.armed = linkFresh && sv.msg.state == FS_ARMED;
    ss.motionPermitted = linkFresh && (sv.msg.outputs & 2);
    ss.bladesPermitted = linkFresh && (sv.msg.outputs & 4);
    ap.onSafety(ss);

    const double wheel = readWheelAngle();
    const double pedal = readPedalPosition();
    const furrow::AutopilotOutput out = ap.step(t, wheel, pedal);

    // Actuators: the bridges only have supply while the safety MCU closes drive_a/drive_b.
    if (ss.armed) {
      steerDrive(out.steerDuty);
      pedalDrive(out.pedalDuty);
    } else {
      // Not armed: still servo the pedal actuator to neutral if it has power (it will not), and
      // keep the bridges inhibited.
      actuatorsDisable();
    }
    g.reqMotion = out.reqMotion;
    g.reqBlades = out.reqBlades;
    g.reqStop = out.reqStop || actuatorsHealth().steerTripped || actuatorsHealth().pedalTripped;
    g.mode = static_cast<uint8_t>(out.mode);
    g.controlCycles.fetch_add(1);

    const double us = double(esp_timer_get_time() - t0);
    loopMax = std::max(loopMax, us);
    if (++telemDiv >= 10) {  // 10 Hz telemetry snapshot
      telemDiv = 0;
      Telemetry tm;
      tm.t = t;
      tm.out = out;
      tm.pose = ap.pose();
      tm.sigma = ap.positionSigma();
      tm.speed = v;
      tm.wheelAngle = wheel;
      tm.pedalPos = pedal;
      tm.loopUs = us;
      tm.loopMaxUs = loopMax;
      tm.gnssFix = static_cast<uint32_t>(gs.fix);
      tm.gnssSats = g.gnssSats;
      tm.gnssSigma = gs.sigma;
      tm.safety = sv;
      tm.pathLength = mission ? mission->path.length() : 0;
      g.telemetry.put(tm);
      loopMax = 0;
    }
  }
}

void startTasks() {
  xTaskCreatePinnedToCore(imuTask, "imu", 3072, nullptr, 22, nullptr, 1);
  xTaskCreatePinnedToCore(controlTask, "control", 16384, nullptr, 20, nullptr, 1);
  xTaskCreatePinnedToCore(linkTask, "link", 4096, nullptr, 19, nullptr, 1);
  xTaskCreatePinnedToCore(gnssTask, "gnss", 6144, nullptr, 12, nullptr, 0);
  xTaskCreatePinnedToCore(radarTask, "radar", 6144, nullptr, 12, nullptr, 0);
}

}  // namespace fw
