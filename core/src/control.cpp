#include "furrow/control.hpp"

#include <algorithm>
#include <cmath>

namespace furrow {

void Pid::reset(double measurement, double output) {
  i_ = output;
  dState_ = 0;
  prevMeas_ = measurement;
  prevOut_ = output;
  first_ = true;
}

double Pid::update(double sp, double meas, double dt) {
  if (dt <= 0) return prevOut_;
  const double e = sp - meas;
  if (first_) {
    prevMeas_ = meas;
    first_ = false;
  }
  // Derivative on measurement avoids derivative kick on setpoint steps.
  const double rawD = -(meas - prevMeas_) / dt;
  const double a = dt / (g_.dFilterTau + dt);
  dState_ += a * (rawD - dState_);
  prevMeas_ = meas;

  const double p = g_.kp * e;
  const double d = g_.kd * dState_;
  double iCand = i_ + g_.ki * e * dt;
  double u = p + iCand + d;
  double uSat = std::clamp(u, g_.outMin, g_.outMax);
  if (g_.rateLimit > 0) {
    const double maxStep = g_.rateLimit * dt;
    uSat = std::clamp(uSat, prevOut_ - maxStep, prevOut_ + maxStep);
  }
  // Anti-windup: back-calculate the integrator toward the saturated output.
  const double kaw = g_.kaw > 0 ? g_.kaw : (g_.kp > 0 && g_.ki > 0 ? g_.ki / g_.kp : 0);
  iCand += kaw * (uSat - u) * dt;
  // Conditional integration: do not integrate further into saturation.
  const bool pushingSat = (u > g_.outMax && e > 0) || (u < g_.outMin && e < 0);
  i_ = pushingSat ? std::clamp(iCand, g_.outMin, g_.outMax) : iCand;
  i_ = std::clamp(i_, g_.outMin, g_.outMax);
  prevOut_ = uSat;
  return uSat;
}

SpeedController::SpeedController(const SpeedControlParams& p) : p_(p), pid_(p.pid) {}

void SpeedController::reset() {
  pid_.reset();
  out_ = 0;
}

double SpeedController::update(double vRef, double vMeas, double dt) {
  // Feed-forward through the identified pedal map (with deadband), PI trims load and slope.
  double ff = 0;
  if (std::fabs(vRef) > 1e-3) ff = std::copysign(p_.deadband + p_.pedalPerMps * std::fabs(vRef), vRef);
  const double trim = pid_.update(vRef, vMeas, dt);
  double target = std::clamp(ff + trim, -1.0, 1.0);
  if (std::fabs(vRef) < 1e-3 && std::fabs(vMeas) < 0.05) {
    target = 0;  // parked: release the pedal fully, do not hold torque
    pid_.reset();
  }
  const double maxStep = p_.pedalRateLimit * dt;
  out_ = std::clamp(target, out_ - maxStep, out_ + maxStep);
  return out_;
}

TrackerOutput PathTracker::update(const Pose2& pose, double v) {
  TrackerOutput out;
  if (!path_ || path_->size() < 2) {
    out.done = true;
    return out;
  }
  const Path& path = *path_;
  Projection pr = path.project(pose.p, hint_, 4.0);
  // Progress is monotone: never jump backwards more than a little (prevents loop-closure aliasing).
  if (pr.s + 0.5 < progress_) {
    pr = path.project(path.at(progress_).p, path.indexAt(progress_, hint_), 1.0);
    pr.lateral = cross(unit(pr.heading), pose.p - pr.point);
  }
  hint_ = pr.idx;
  progress_ = std::max(progress_, pr.s);
  out.progress = progress_;
  out.xte = pr.lateral;
  out.headingErr = wrapAngle(pr.heading - pose.heading);
  const PathPoint ref = path.at(progress_, &hint_);
  out.cutting = (ref.flags & kFlagCut) != 0;

  const double remaining = path.length() - progress_;
  if (remaining < p_.goalTolerance && norm(path.pts.back().p - pose.p) < p_.goalTolerance * 2) {
    out.done = true;
    out.steer = 0;
    out.speed = 0;
    return out;
  }
  if (std::fabs(out.xte) > p_.maxXte) out.lost = true;

  double delta = 0;
  if (p_.type == TrackerType::PurePursuit) {
    const double Ld = std::clamp(p_.l0 + p_.kv * std::fabs(v), p_.lMin, p_.lMax);
    size_t h = hint_;
    // Lookahead point on the path at arc-length distance Ld beyond the projection.
    PathPoint tgt = path.at(std::min(path.length(), progress_ + Ld), &h);
    out.target = tgt.p;
    const Vec2 d = tgt.p - pose.p;
    const double alpha = wrapAngle(std::atan2(d.y, d.x) - pose.heading);
    const double dist = std::max(norm(d), 0.3);
    const double kappa = 2.0 * std::sin(alpha) / dist;
    delta = std::atan(g_.wheelbase * kappa);
  } else {
    // Stanley on the front axle.
    const Vec2 front = pose.p + unit(pose.heading) * g_.wheelbase;
    // Project the front axle only onto the stretch just ahead of the rear-axle progress, so tight
    // Dubins loops (radius ~ wheelbase) cannot alias it onto a neighbouring leg.
    Projection pf = path.project(front, hint_, g_.wheelbase + 1.0);
    if (pf.s < progress_ || pf.s > progress_ + g_.wheelbase + 1.0) {
      size_t h = hint_;
      const PathPoint q = path.at(std::min(path.length(), progress_ + g_.wheelbase), &h);
      pf.point = q.p;
      pf.heading = q.heading;
      pf.curvature = q.curvature;
      pf.lateral = cross(unit(q.heading), front - q.p);
    }
    const double eF = pf.lateral;
    const double he = wrapAngle(pf.heading - pose.heading);
    const double ff = std::atan(g_.wheelbase * pf.curvature);
    delta = he + std::atan2(-p_.kStanley * eF, std::fabs(v) + p_.kSoft) + ff;
    out.target = pf.point;
  }
  out.steer = std::clamp(delta, -g_.maxSteer, g_.maxSteer);

  // Speed: path profile, slowed by tracking error, and by steering saturation.
  double vRef = ref.speed;
  vRef /= (1.0 + p_.kXteSlow * std::fabs(out.xte) + p_.kHeadSlow * std::fabs(out.headingErr));
  if (std::fabs(delta) > g_.maxSteer) vRef *= 0.6;
  // Always creep forward unless at the end (avoid stalling at speed-profile zeros).
  if (remaining > p_.goalTolerance) vRef = std::max(vRef, 0.25);
  out.speed = vRef;
  return out;
}

}  // namespace furrow
