// Control: actuator servos (PID), speed control, and path tracking (pure pursuit, Stanley).
#pragma once
#include <cstddef>

#include "furrow/geometry.hpp"
#include "furrow/path.hpp"

namespace furrow {

struct VehicleGeometry {
  double wheelbase = 1.22;     // m, D170 (48 in)
  double maxSteer = 0.90;      // rad at the road wheels
  double maxSteerRate = 1.2;   // rad/s, column motor through the steering box
  double track = 0.80;         // m, front track
};

// PID with derivative-on-measurement (first-order filtered), conditional integration and
// back-calculation anti-windup, output saturation and optional output rate limit.
struct PidGains {
  double kp = 0, ki = 0, kd = 0;
  double dFilterTau = 0.02;  // s
  double outMin = -1, outMax = 1;
  double rateLimit = 0;      // output units per second, 0 = off
  double kaw = 0;            // back-calculation gain (1/s); 0 means 1/Ti heuristic
};

class Pid {
 public:
  explicit Pid(const PidGains& g = PidGains()) : g_(g) {}
  void setGains(const PidGains& g) { g_ = g; }
  void reset(double measurement = 0, double output = 0);
  double update(double setpoint, double measurement, double dt);
  double integral() const { return i_; }

 private:
  PidGains g_;
  double i_ = 0, dState_ = 0, prevMeas_ = 0, prevOut_ = 0;
  bool first_ = true;
};

// Hydrostatic speed controller: commanded pedal position in [-1, 1] (1 = full forward).
struct SpeedControlParams {
  double pedalPerMps = 0.35;  // feed-forward: pedal fraction per m/s (identified on the vehicle)
  double deadband = 0.08;     // pedal fraction before the hydro moves
  PidGains pid{0.25, 0.30, 0.0, 0.05, -0.4, 0.4, 0, 0};
  double pedalRateLimit = 0.8;  // per second
};

class SpeedController {
 public:
  explicit SpeedController(const SpeedControlParams& p = SpeedControlParams());
  void reset();
  double update(double vRef, double vMeas, double dt);

 private:
  SpeedControlParams p_;
  Pid pid_;
  double out_ = 0;
};

enum class TrackerType { PurePursuit, Stanley };

struct TrackerParams {
  TrackerType type = TrackerType::PurePursuit;
  // Pure pursuit lookahead Ld = clamp(l0 + kv * |v|, lMin, lMax).
  double l0 = 0.9, kv = 0.6, lMin = 0.8, lMax = 3.0;
  // Stanley: delta = heading_err + atan(k e / (v + kSoft)) + feed-forward from curvature.
  double kStanley = 1.2, kSoft = 0.4;
  // Speed reduction when off the path: v *= 1 / (1 + kXte*|e| + kHead*|heading_err|).
  double kXteSlow = 1.5, kHeadSlow = 1.0;
  double goalTolerance = 0.25;  // m
  double maxXte = 1.0;          // m; beyond this the tracker reports "lost"
};

struct TrackerOutput {
  double steer = 0;      // rad, road-wheel angle command
  double speed = 0;      // m/s reference
  double xte = 0;        // m, signed cross-track error at the rear axle
  double headingErr = 0; // rad
  double progress = 0;   // arc length reached on the path
  bool cutting = false;  // blade request from path flags
  bool done = false;
  bool lost = false;
  Vec2 target;           // lookahead point (for display)
};

class PathTracker {
 public:
  PathTracker(const VehicleGeometry& g, const TrackerParams& p) : g_(g), p_(p) {}
  void setPath(const Path* path) { path_ = path; hint_ = 0; progress_ = 0; }
  void setParams(const TrackerParams& p) { p_ = p; }
  void resumeAt(double s) { progress_ = s; hint_ = path_ ? path_->indexAt(s) : 0; }
  double progress() const { return progress_; }
  // pose = rear-axle pose; v = measured forward speed.
  TrackerOutput update(const Pose2& pose, double v);

 private:
  VehicleGeometry g_;
  TrackerParams p_;
  const Path* path_ = nullptr;
  size_t hint_ = 0;
  double progress_ = 0;
};

}  // namespace furrow
