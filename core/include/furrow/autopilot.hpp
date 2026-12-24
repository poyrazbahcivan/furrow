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
  kPauseBlocked = 32,  // obstacle persists and no safe detour exists: operator needed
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
  double obstacleStop = 2.0;     // m from the bumper; leaves room for a curvature-bounded sidestep
  double obstacleSlow = 5.0;     // m, slow down linearly from here
  // Radar tracks are point reflectors of unknown size: the corridor is the body half-width
  // (0.62 m) plus a 0.35 m object radius and 0.08 m margin.
  double corridorHalfWidth = 1.05;
  double sideClearance = 0.30;     // m, beside the body: a track closer than this stops motion
  double obstacleClearTime = 2.0;// s clear before resuming
  // Positioning policy (1-sigma horizontal): normal below `gnssSlowSigma`; reduced speed up to
  // `gnssDegradedSigma`; pause above it and resume below `gnssResumeSigma`; operator after
  // `gnssBlockedTime` of continuous pause.
  double gnssSlowSigma = 0.10;
  double gnssSlowSpeed = 0.6;      // m/s
  double gnssDegradedSigma = 0.25;
  double gnssResumeSigma = 0.08;
  double gnssBlockedTime = 30.0;   // s
  // RTK-poor zone escape: after `gnssEscapeWait` paused, mark a disk of `poorZoneRadius` and
  // transit (blades off, slow) to the next path point outside all known poor zones, allowing
  // uncertainty up to `gnssEscapeSigma` while doing so. Skipped area is reported.
  double gnssEscapeWait = 5.0;
  double poorZoneRadius = 3.0;
  double gnssEscapeSigma = 0.5;
  double steerFaultError = 0.25;   // rad sustained error -> steering fault
  double steerFaultTime = 1.5;     // s
  double fenceFrontOffset = 1.45;  // m, bumper point checked against the fence
  double bladeSpinUp = 2.0;        // s to wait after the PTO engages before cutting forward
  double radarOffset = 1.45;       // m, radar position ahead of the rear axle
  double detourWait = 8.0;         // s an obstacle must persist before detouring
  double detourObstacleRadius = 0.5;  // m, assumed radius of an unknown obstacle
  double bodyHalfWidth = 0.62;     // m
  double detourTurnRadius = 1.1;   // m (> geometric minimum ~0.97 for tracking margin)
  int radarConfirmM = 3, radarConfirmN = 5;  // M-of-N frames before an obstacle is believed
  // World-frame obstacle tracks: detections within `trackGate` of a track update it; a track is
  // confirmed after M hits in the last N frames and then held for `trackHold` s even when the
  // radar loses it (near-field blind zone, FOV edge in turns). Clutter does not repeat in the
  // world frame, so it never confirms.
  double trackGate = 0.6;      // m
  double trackHold = 15.0;     // s
  double trackMaxRange = 8.0;  // m, ignore detections beyond this for tracking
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

  // Control step at a fixed rate (100 Hz). wheelAngle: road-wheel angle sensor. actuatorPos: the
  // pedal actuator's own position feedback. The actuator is servoed on its own position (not the
  // pedal's) because the fail-safe latch decouples them: when motion is not permitted the
  // actuator is driven back to neutral, the only position where the latch can re-engage.
  AutopilotOutput step(double t, double wheelAngle, double actuatorPos);

  const Ekf& ekf() const { return ekf_; }
  Mode mode() const { return mode_; }
  Pose2 pose() const;  // rear-axle pose estimate
  double positionSigma() const;

 private:
  void stationaryBiasUpdate(double t);
  bool obstacleInCorridor(const Pose2& p, double* nearest, Vec2* where) const;
  bool planDetour(const Pose2& from, Vec2 obs);
  bool planTransitTo(const Pose2& from, double sTarget, const Vec2* obs, const Pose2* via = nullptr);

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
  struct Track {
    Vec2 p;
    uint8_t hist = 0;  // per-frame hit bits, newest in bit 0
    bool confirmed = false;
    double lastSeen = -1e9;
  };
  Track tracks_[32];
  int nTracks_ = 0;
  int radarFrames_ = 0;
  void updateTracks(double t);
  double lastObstacleT_ = -1e9;
  double radarT_ = -1e9;
  double steerErrSince_ = -1;
  double bladesOnSince_ = -1;
  double gnssPauseSince_ = -1;
  // Obstacle detour
  Path detour_;
  PathTracker detourTracker_;
  bool detouring_ = false;
  double rejoinS_ = 0;
  Vec2 obsWorld_;
  double obstacleSince_ = -1, lastDetourTry_ = -1e9;
  bool escaping_ = false;
  Vec2 poorZones_[64];
  int nPoorZones_ = 0;
  double skippedLength_ = 0;

 public:
  bool detouring() const { return detouring_; }
  int confirmedTracks() const {
    int c = 0;
    for (int i = 0; i < nTracks_; ++i) c += tracks_[i].confirmed;
    return c;
  }
  bool escaping() const { return escaping_; }
  int poorZoneCount() const { return nPoorZones_; }
  const Vec2* poorZones() const { return poorZones_; }
  double skippedLength() const { return skippedLength_; }
  const Path& detourPath() const { return detour_; }
};

}  // namespace furrow
