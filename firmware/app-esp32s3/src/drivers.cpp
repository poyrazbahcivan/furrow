#include "drivers.hpp"

#include <Arduino.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <driver/mcpwm_cap.h>
#include <driver/spi_master.h>
#include <esp_timer.h>

#include <algorithm>
#include <atomic>
#include <cmath>

#include "board.hpp"

namespace fw {

// ---------------------------------------------------------------- IMU (BMI088 gyro)
// Gyro die: CHIP_ID 0x00 = 0x0F, RANGE 0x0F = 0x03 (+-250 dps, 131.072 LSB/dps), BANDWIDTH 0x10 =
// 0x02 (ODR 1 kHz, filter 116 Hz). Sampled at 1 kHz and box-car averaged over each 10 ms control
// period: the average's first null sits at 100 Hz, so engine and blade vibration alias weakly.
// Gyro SPI reads return data right after the address byte (the accel die needs a dummy byte).
namespace {
spi_device_handle_t g_gyro = nullptr;
constexpr uint8_t kGyroChipId = 0x00, kGyroRange = 0x0F, kGyroBw = 0x10, kGyroZLsb = 0x06;
constexpr float kGyroLsbPerDps = 131.072f;

uint8_t gyroReg(uint8_t reg, uint8_t val, bool read) {
  spi_transaction_t t = {};
  t.length = 16;
  t.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
  t.tx_data[0] = read ? (reg | 0x80) : reg;
  t.tx_data[1] = val;
  spi_device_polling_transmit(g_gyro, &t);
  return t.rx_data[1];
}
}  // namespace

bool imuInit() {
  spi_bus_config_t bus = {};
  bus.mosi_io_num = board::kImuMosi;
  bus.miso_io_num = board::kImuMiso;
  bus.sclk_io_num = board::kImuSck;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED) != ESP_OK) return false;
  spi_device_interface_config_t dev = {};
  dev.clock_speed_hz = 8 * 1000 * 1000;  // BMI088 max 10 MHz
  dev.mode = 0;
  dev.spics_io_num = board::kImuCsGyro;
  dev.queue_size = 1;
  if (spi_bus_add_device(SPI2_HOST, &dev, &g_gyro) != ESP_OK) return false;
  pinMode(board::kImuCsAccel, OUTPUT);
  digitalWrite(board::kImuCsAccel, HIGH);  // accel die deselected (not used by the estimator)
  if (gyroReg(kGyroChipId, 0, true) != 0x0F) return false;
  gyroReg(kGyroRange, 0x03, false);
  gyroReg(kGyroBw, 0x02, false);
  delay(30);  // gyro start-up time after configuration
  return gyroReg(kGyroRange, 0, true) == 0x03;
}

bool imuReadGyroZ(float* out) {
  spi_transaction_t t = {};
  t.length = 24;
  t.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
  t.tx_data[0] = kGyroZLsb | 0x80;
  if (spi_device_polling_transmit(g_gyro, &t) != ESP_OK) return false;
  const int16_t raw = static_cast<int16_t>(t.rx_data[1] | (t.rx_data[2] << 8));  // LSB first
  *out = (raw / kGyroLsbPerDps) * static_cast<float>(M_PI / 180.0);
  return true;
}

// ---------------------------------------------------------------- Odometry (MCPWM capture)
namespace {
struct Wheel {
  std::atomic<uint32_t> lastRise{0}, period{0};
  std::atomic<int64_t> lastEdgeUs{0};
  std::atomic<int8_t> dir{1};
  uint32_t riseTick = 0;
};
Wheel g_wheel[2];
uint32_t g_capHz = 80000000;
double g_pitch = 1.596 / 36.0;
constexpr int64_t kStallUs = 400000;      // below ~0.11 m/s the period exceeds this -> report 0
constexpr double kDirThresholdUs = 67.0;  // between the 45 us and 90 us pulse widths

bool IRAM_ATTR onCapture(mcpwm_cap_channel_handle_t, const mcpwm_capture_event_data_t* e, void* ctx) {
  Wheel* w = static_cast<Wheel*>(ctx);
  if (e->cap_edge == MCPWM_CAP_EDGE_POS) {
    const uint32_t prev = w->riseTick;
    w->riseTick = e->cap_value;
    w->period.store(e->cap_value - prev, std::memory_order_relaxed);
    w->lastEdgeUs.store(esp_timer_get_time(), std::memory_order_relaxed);
  } else {
    const double widthUs = (e->cap_value - w->riseTick) * 1e6 / g_capHz;
    w->dir.store(widthUs < kDirThresholdUs ? 1 : -1, std::memory_order_relaxed);
  }
  return false;
}
}  // namespace

bool odomInit(double pitch) {
  g_pitch = pitch;
  mcpwm_cap_timer_handle_t timer = nullptr;
  mcpwm_capture_timer_config_t tc = {};
  tc.group_id = 0;
  tc.clk_src = MCPWM_CAPTURE_CLK_SRC_DEFAULT;
  if (mcpwm_new_capture_timer(&tc, &timer) != ESP_OK) return false;
  mcpwm_capture_timer_get_resolution(timer, &g_capHz);
  const int pins[2] = {board::kWheelL, board::kWheelR};
  for (int i = 0; i < 2; ++i) {
    mcpwm_cap_channel_handle_t ch = nullptr;
    mcpwm_capture_channel_config_t cc = {};
    cc.gpio_num = pins[i];
    cc.prescale = 1;
    cc.flags.pos_edge = true;
    cc.flags.neg_edge = true;
    if (mcpwm_new_capture_channel(timer, &cc, &ch) != ESP_OK) return false;
    gpio_pullup_en(static_cast<gpio_num_t>(pins[i]));  // open-collector sensor output (board also fits 4k7)
    mcpwm_capture_event_callbacks_t cbs = {};
    cbs.on_cap = onCapture;
    mcpwm_capture_channel_register_event_callbacks(ch, &cbs, &g_wheel[i]);
    mcpwm_capture_channel_enable(ch);
  }
  mcpwm_capture_timer_enable(timer);
  mcpwm_capture_timer_start(timer);
  return true;
}

double odomSpeed() {
  const int64_t now = esp_timer_get_time();
  double sum = 0;
  int n = 0;
  for (auto& w : g_wheel) {
    const uint32_t p = w.period.load(std::memory_order_relaxed);
    const int64_t age = now - w.lastEdgeUs.load(std::memory_order_relaxed);
    double v = 0;
    if (p > 0 && age < kStallUs) {
      // Waiting longer than one period since the last edge means the wheel is slowing: bound the
      // estimate by the elapsed time so deceleration is seen before the next edge arrives.
      const double periodS = std::max(p / double(g_capHz), age * 1e-6);
      v = w.dir.load(std::memory_order_relaxed) * g_pitch / periodS;
    }
    sum += v;
    ++n;
  }
  return sum / n;
}

// ---------------------------------------------------------------- Actuators
namespace {
constexpr int kPwmHz = 20000, kPwmBits = 10;
// Infineon BTN8982TA half-bridges: I_load = kILIS * V_IS / R_IS with kILIS = 19.5k (typical) and
// R_IS = 1 kohm -> 0.0195 A per mV at the pin. kILIS spreads +-20 % part to part: limits have margin.
constexpr double kIsAmpsPerMv = 19500.0 * 1e-3 / 1000.0;
constexpr double kSteerLimitA = 18.0, kPedalLimitA = 6.0;
constexpr int64_t kTripUs = 200000;
std::atomic<bool> g_steerTrip{false}, g_pedalTrip{false};
int64_t g_steerOverSince = -1, g_pedalOverSince = -1;
double g_steerA = 0, g_pedalA = 0;

void bridge(int pinA, int pinB, double duty) {
  duty = std::clamp(duty, -1.0, 1.0);
  const uint32_t d = static_cast<uint32_t>(std::lround(std::fabs(duty) * ((1 << kPwmBits) - 1)));
  // One half-bridge switches PWM, the other holds its low side on: current recirculates through the
  // low sides during the off time (slow decay, smooth torque at low duty).
  ledcWrite(pinA, duty >= 0 ? d : 0);
  ledcWrite(pinB, duty < 0 ? d : 0);
}

void trip(double amps, double limit, int64_t& since, std::atomic<bool>& flag) {
  const int64_t now = esp_timer_get_time();
  if (amps > limit) {
    if (since < 0) since = now;
    if (now - since > kTripUs) flag = true;
  } else {
    since = -1;
  }
}
}  // namespace

void actuatorsInit() {
  for (int p : {board::kSteerInA, board::kSteerInB, board::kPedalInA, board::kPedalInB}) ledcAttach(p, kPwmHz, kPwmBits);
  pinMode(board::kSteerInh, OUTPUT);
  pinMode(board::kPedalInh, OUTPUT);
  actuatorsDisable();
}

void steerDrive(double duty) {
  g_steerA = readRawMv(board::kSteerIs) * kIsAmpsPerMv;
  trip(g_steerA, kSteerLimitA, g_steerOverSince, g_steerTrip);
  if (g_steerTrip) duty = 0;
  digitalWrite(board::kSteerInh, g_steerTrip ? LOW : HIGH);
  bridge(board::kSteerInA, board::kSteerInB, duty);
}

void pedalDrive(double duty) {
  g_pedalA = readRawMv(board::kPedalIs) * kIsAmpsPerMv;
  trip(g_pedalA, kPedalLimitA, g_pedalOverSince, g_pedalTrip);
  if (g_pedalTrip) duty = 0;
  digitalWrite(board::kPedalInh, g_pedalTrip ? LOW : HIGH);
  bridge(board::kPedalInA, board::kPedalInB, duty);
}

void actuatorsDisable() {
  bridge(board::kSteerInA, board::kSteerInB, 0);
  bridge(board::kPedalInA, board::kPedalInB, 0);
  digitalWrite(board::kSteerInh, LOW);
  digitalWrite(board::kPedalInh, LOW);
}

ActuatorHealth actuatorsHealth() { return {g_steerA, g_pedalA, g_steerTrip, g_pedalTrip}; }

void actuatorsResetTrip() {
  g_steerTrip = g_pedalTrip = false;
  g_steerOverSince = g_pedalOverSince = -1;
}

// ---------------------------------------------------------------- Analog + calibration
namespace {
Calibration g_cal;

double piecewise(int mv, int lo, int mid, int hi, double vLo, double vHi) {
  // Two linear segments through (lo, vLo), (mid, 0), (hi, vHi): handles a sensor that is not centred.
  if (mv <= mid) return mid == lo ? 0 : vLo * double(mid - mv) / double(mid - lo);
  return hi == mid ? 0 : vHi * double(mv - mid) / double(hi - mid);
}
}  // namespace

Calibration& calibration() { return g_cal; }

void calibrationLoad() {
  Preferences p;
  p.begin("furrow-cal", true);
  g_cal.wasLeftMv = p.getInt("wasL", g_cal.wasLeftMv);
  g_cal.wasCenterMv = p.getInt("wasC", g_cal.wasCenterMv);
  g_cal.wasRightMv = p.getInt("wasR", g_cal.wasRightMv);
  g_cal.wasLeftRad = p.getDouble("wasLrad", g_cal.wasLeftRad);
  g_cal.wasRightRad = p.getDouble("wasRrad", g_cal.wasRightRad);
  g_cal.pedalRevMv = p.getInt("pedR", g_cal.pedalRevMv);
  g_cal.pedalNeutralMv = p.getInt("pedN", g_cal.pedalNeutralMv);
  g_cal.pedalFwdMv = p.getInt("pedF", g_cal.pedalFwdMv);
  g_cal.toothPitchM = p.getDouble("pitch", g_cal.toothPitchM);
  p.end();
}

void calibrationSave() {
  Preferences p;
  p.begin("furrow-cal", false);
  p.putInt("wasL", g_cal.wasLeftMv);
  p.putInt("wasC", g_cal.wasCenterMv);
  p.putInt("wasR", g_cal.wasRightMv);
  p.putDouble("wasLrad", g_cal.wasLeftRad);
  p.putDouble("wasRrad", g_cal.wasRightRad);
  p.putInt("pedR", g_cal.pedalRevMv);
  p.putInt("pedN", g_cal.pedalNeutralMv);
  p.putInt("pedF", g_cal.pedalFwdMv);
  p.putDouble("pitch", g_cal.toothPitchM);
  p.end();
}

int readRawMv(int pin) { return analogReadMilliVolts(pin); }

double readWheelAngle() {
  const int mv = readRawMv(board::kWheelAngle);
  // The sensor voltage rises toward the right stop on this mounting: left stop = lo.
  return piecewise(mv, g_cal.wasLeftMv, g_cal.wasCenterMv, g_cal.wasRightMv, g_cal.wasLeftRad, g_cal.wasRightRad);
}

double readPedalPosition() {
  const int mv = readRawMv(board::kPedalPos);
  return std::clamp(piecewise(mv, g_cal.pedalRevMv, g_cal.pedalNeutralMv, g_cal.pedalFwdMv, -1.0, 1.0), -1.2, 1.2);
}

}  // namespace fw
