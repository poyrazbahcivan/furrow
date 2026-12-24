// Furrow main board, ESP32-S3 side. Must match hardware/main-board (schematic sheet "App MCU").
#pragma once
#include <driver/gpio.h>

namespace board {
// RTK receiver (Unicore UM982), UART1
constexpr int kGnssUart = 1, kGnssTx = 17, kGnssRx = 18, kGnssBaud = 460800;
// Safety MCU link, UART2 (460800 8N1, furrow_protocol frames)
constexpr int kLinkUart = 2, kLinkTx = 21, kLinkRx = 47, kLinkBaud = 460800;
// 60 GHz radar (TI IWR6843AOP), UART0 data port; console is on native USB
constexpr int kRadarUart = 0, kRadarTx = 43, kRadarRx = 44, kRadarBaud = 921600;
// IMU (Bosch BMI088: separate gyro and accel dies, built for high-vibration robots), SPI2
constexpr int kImuSck = 12, kImuMosi = 11, kImuMiso = 13, kImuCsGyro = 10, kImuCsAccel = 14, kImuInt = 9;
// GNSS pulse-per-second (latency calibration)
constexpr int kGnssPps = 42;
// Steering column motor: two smart half-bridges (Infineon BTN8982TA: IN_A, IN_B), shared inhibit (INH)
constexpr int kSteerInA = 5, kSteerInB = 6, kSteerInh = 7;
// Pedal actuator: two smart half-bridges
constexpr int kPedalInA = 15, kPedalInB = 16, kPedalInh = 8;
// Analog (ADC1): half-bridge current sense (IS), wheel-angle sensor, pedal actuator position
constexpr int kSteerIs = 1, kPedalIs = 2, kWheelAngle = 3, kPedalPos = 4;
// Directional gear-tooth sensors on the rear wheels (36-tooth target rings), MCPWM capture
constexpr int kWheelL = 40, kWheelR = 41;
// Status LED (WS2812)
constexpr int kLed = 48;
// Reserved: TWAI (CAN) 38/39 for future ISOBUS / tractor work
}  // namespace board
