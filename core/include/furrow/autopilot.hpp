// Autopilot: the application-level control loop. The ESP32 firmware's control task and the
// simulator both run exactly this class; only the drivers around it differ.
//
// Responsibilities: state estimation (EKF), mission state machine, path tracking, speed and
// actuator servos, probabilistic geofence, obstacle response, GNSS degradation policy, and the
// requests sent to the independent safety supervisor (which may veto all of them).
#pragma once
#include <cstdint>

#include "furrow/control.hpp"
#include "furrow/ekf.hpp"
#include "furrow/geofence.hpp"
#include "furrow/path.hpp"

namespace furrow {

enum class GnssFix : uint8_t { None = 0, Single = 1, Float = 2, Fixed = 3 };

enum class Mode : uint8_t {
  Idle = 0,      // parked, no mission running
  Align,         // single-antenna kits: short straight drive to observe heading
  Auto,          // following the mission path
  Paused,        // stopped by operator, obstacle, or degraded positioning; resumes automatically or on request
  Done,          // mission complete
  Fault          // protective stop requested; needs operator
};

enum PauseReason : uint16_t {
  kPauseOperator = 1,
  kPauseObstacle = 2,
  kPauseGnss = 4,
  kPauseLost = 8,
  kPauseSafety = 16,   // safety supervisor not armed / motion not permitted
};

enum FaultReason : uint16_t {
  kFaultGeofence = 1,
  kFaultEstimator = 2,
  kFaultSteering = 4,  // steering does not follow command (stall / disconnected)
  kFaultPedal = 8,
};

struct AutopilotConfig {
  VehicleGeometry geom;
  TrackerParams tracker;
  SpeedControlParams speed;
  PidGains steerServo{6.0, 2.0, 0.08, 0.01, -1, 1, 0, 0};  // road-wheel angle -> motor duty
  PidGains pedalServo{8.0, 0.0, 0.0, 0.01, -1, 1, 0, 0};   // pedal fraction -> actuator duty
  EkfParams ekf;
  GeofenceParams fence;
  bool dualAntenna = true;
  double alignDistance = 2.5;    // m of straight driving for single-antenna heading init
  double alignSpeed = 0.4;       // m/s
  double obstacleStop = 1.6;     // m, stop if an obstacle is in the corridor closer than this
  double obstacleSlow = 4.5;     // m, slow down linearly from here
  double corridorHalfWidth = 0.75;
  double obstacleClearTime = 2.0;// s clear before resuming
  double gnssDegradedSigma = 0.10; // m, 1-sigma position beyond which we pause
  double gnssResumeSigma = 0.05;   // m
  double steerFaultError = 0.25;   // rad sustained error -> steering fault
  double steerFaultTime = 1.5;     // s
};

struct GnssSample {
  double tMeas = 0;  // time of validity (s)
  double e = 0, n = 0;
  double sigma = 1;  // 1-sigma horizontal (m)
  GnssFix fix = GnssFix::None;
  bool hasHeading = false;
  double heading = 0, headingSigma = 1;  // rad, ENU convention
};

struct RadarTarget {
  double range = 0, bearing = 0;  // m, rad (body frame, + left)
};

struct SafetyStatus {
  bool armed = false;          // supervisor in ARMED
  bool motionPermitted = false;// pedal_hold output currently on
  bool bladesPermitted = false;
};

struct AutopilotOutput {
  double steerDuty = 0;   // [-1, 1] column motor
  double pedalDuty = 0;   // [-1, 1] pedal actuator velocity
  bool reqMotion = false;
  bool reqBlades = false;
  bool reqStop = false;
  Mode mode = Mode::Idle;
  uint16_t pause = 0;
  uint16_t fault = 0;
  // Diagnostics
  double steerCmd = 0, speedCmd = 0, pedalCmd = 0;
  double xte = 0, headingErr = 0, progress = 0;
  double fenceDistance = 0, fencePOut = 0, fenceSpeedLimit = 0;
  Vec2 target;
};

class Autopilot {
 public:
  explicit Autopilot(const AutopilotConfig& c = AutopilotConfig());

  void setMission(const Path* path, const Region* fence);
  void start();
  void pause();   // operator pause
  void resume();  // operator resume
  void abort();   // back to Idle

  // Sensor inputs (call as samples arrive).
  void onImu(double t, double gyroZ);
  void onWheelSpeed(double t, double speed);
  void onGnss(const GnssSample& g);
  void onRadar(double t, const RadarTarget* targets, int n);
  void onSafety(const SafetyStatus& s) { safety_ = s; }

  // Control step at a fixed rate (100 Hz). wheelAngle and pedalPos are actuator feedback.
  AutopilotOutput step(double t, double wheelAngle, double pedalPos);

  const Ekf& ekf() const { return ekf_; }
  Mode mode() const { return mode_; }
  Pose2 pose() const;  // rear-axle pose estimate
  double positionSigma() const;

 private:
  void stationaryBiasUpdate(double t);
  bool obstacleInCorridor(double* nearest) const;

  AutopilotConfig cfg_;
  Ekf ekf_;
  PathTracker tracker_;
  SpeedController speedCtl_;
  Pid steerPid_, pedalPid_;
  const Path* path_ = nullptr;
  const Region* fence_ = nullptr;
  SafetyStatus safety_;

  Mode mode_ = Mode::Idle;
  uint16_t pause_ = 0, fault_ = 0;
  double lastT_ = -1;
  double gyro_ = 0, wheel_ = 0;
  bool haveImu_ = false;
  GnssSample lastGnss_;
  bool haveGnss_ = false;
  // Align phase
  Vec2 alignStart_;
  bool alignStarted_ = false;
  // Stationary bias estimation
  double statSince_ = -1, statSum_ = 0;
  int statN_ = 0;
  // Obstacles (body-frame points from the latest radar frame)
  RadarTarget targets_[16];
  int nTargets_ = 0;
  double lastObstacleT_ = -1e9;
  double radarT_ = -1e9;
  double steerErrSince_ = -1;
};

}  // namespace furrow
