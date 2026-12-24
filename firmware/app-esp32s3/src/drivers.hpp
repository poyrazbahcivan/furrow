// Board drivers for the application MCU.
#pragma once
#include <cstdint>

namespace fw {

// ICM-42688-P gyro, sampled at 1 kHz by imuTask and averaged per 10 ms control cycle.
bool imuInit();
bool imuReadGyroZ(float* radPerS);  // one sample, rad/s, ENU (counter-clockwise positive)

// Directional gear-tooth sensors, MCPWM capture at the APB clock (80 MHz).
// speed = tooth pitch / tooth period; direction from the sensor's pulse width (Allegro ATS667-type
// encoding: ~45 us forward, ~90 us reverse); zero after kStallMs without an edge.
bool odomInit(double toothPitchM);
double odomSpeed();  // m/s at the rear-axle centre, signed

// Steering column motor and pedal actuator, each an H-bridge of two smart half-bridges.
// duty in [-1, 1]; the half-bridge supply itself is switched by the safety MCU (drive_a/drive_b).
void actuatorsInit();
void steerDrive(double duty);
void pedalDrive(double duty);
void actuatorsDisable();
// Current-sense based stall protection (per-bridge, 200 ms above limit -> latched off).
struct ActuatorHealth {
  double steerAmps = 0, pedalAmps = 0;
  bool steerTripped = false, pedalTripped = false;
};
ActuatorHealth actuatorsHealth();
void actuatorsResetTrip();

// Analog sensors with two/three-point calibration from NVS.
struct Calibration {
  int wasLeftMv = 600, wasCenterMv = 1650, wasRightMv = 2700;  // wheel-angle sensor
  double wasLeftRad = 0.90, wasRightRad = -0.90;               // road-wheel angle at the stops
  int pedalRevMv = 400, pedalNeutralMv = 1650, pedalFwdMv = 2900;
  double toothPitchM = 1.596 / 36.0;                           // 20x10-8 rear tyre, 36 teeth
};
Calibration& calibration();
void calibrationLoad();
void calibrationSave();
double readWheelAngle();     // rad, + left
double readPedalPosition();  // [-1, 1], + forward
int readRawMv(int pin);

}  // namespace fw
