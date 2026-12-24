#include "furrow/autopilot.hpp"

#include <algorithm>
#include <cmath>

namespace furrow {

Autopilot::Autopilot(const AutopilotConfig& c)
    : cfg_(c), ekf_(c.ekf), tracker_(c.geom, c.tracker), speedCtl_(c.speed), steerPid_(c.steerServo),
      pedalPid_(c.pedalServo) {}

void Autopilot::setMission(const Path* path, const Region* fence) {
  path_ = path;
  fence_ = fence;
  tracker_.setPath(path);
  mode_ = Mode::Idle;
  pause_ = fault_ = 0;
}

void Autopilot::start() {
  if (!path_ || path_->size() < 2) return;
  pause_ = 0;
  fault_ = 0;
  if (!ekf_.initialised()) {
    mode_ = Mode::Align;
    alignStarted_ = false;
  } else {
    // Resume from the closest point near the stored progress, or the start of the path.
    mode_ = Mode::Auto;
  }
}

void Autopilot::pause() {
  if (mode_ == Mode::Auto || mode_ == Mode::Paused || mode_ == Mode::Align) pause_ |= kPauseOperator;
}

void Autopilot::resume() {
  pause_ &= static_cast<uint16_t>(~(kPauseOperator | kPauseLost));
  if (mode_ == Mode::Fault && !(fault_ & kFaultGeofence)) {
    fault_ = 0;
    mode_ = Mode::Paused;
  }
}

void Autopilot::abort() {
  mode_ = Mode::Idle;
  pause_ = fault_ = 0;
}

void Autopilot::onImu(double, double gyroZ) {
  gyro_ = gyroZ;
  haveImu_ = true;
}

void Autopilot::onWheelSpeed(double, double speed) { wheel_ = speed; }

void Autopilot::onGnss(const GnssSample& g) {
  lastGnss_ = g;
  haveGnss_ = true;
  if (g.fix == GnssFix::None) return;
  const real lx = cfg_.ekf.leverX, ly = cfg_.ekf.leverY;
  if (!ekf_.initialised()) {
    if (cfg_.dualAntenna && g.fix == GnssFix::Fixed && g.hasHeading) {
      const double c = std::cos(g.heading), s = std::sin(g.heading);
      ekf_.init(static_cast<real>(g.e - (c * lx - s * ly)), static_cast<real>(g.n - (s * lx + c * ly)),
                static_cast<real>(g.heading), static_cast<real>(g.sigma * 2), static_cast<real>(g.headingSigma * 2),
                g.tMeas);
    }
    return;
  }
  ekf_.updatePosition(static_cast<real>(g.e), static_cast<real>(g.n), static_cast<real>(g.sigma), g.tMeas);
  if (g.hasHeading && g.fix == GnssFix::Fixed)
    ekf_.updateHeading(static_cast<real>(g.heading), static_cast<real>(g.headingSigma), g.tMeas);
}

void Autopilot::onRadar(double t, const RadarTarget* targets, int n) {
  nTargets_ = std::min(n, 16);
  for (int i = 0; i < nTargets_; ++i) targets_[i] = targets[i];
  radarT_ = t;
}

Pose2 Autopilot::pose() const {
  const auto& x = ekf_.x();
  return {{x(0, 0), x(1, 0)}, x(2, 0)};
}

double Autopilot::positionSigma() const {
  const auto& P = ekf_.P();
  return std::sqrt(std::max(0.0, 0.5 * double(P(0, 0) + P(1, 1))));
}

void Autopilot::stationaryBiasUpdate(double t) {
  if (!ekf_.initialised() || !haveImu_) return;
  if (std::fabs(wheel_) < 1e-3) {
    if (statSince_ < 0) {
      statSince_ = t;
      statSum_ = 0;
      statN_ = 0;
    }
    statSum_ += gyro_;
    ++statN_;
    if (t - statSince_ >= 0.5 && statN_ > 10) {
      // Per-sample white noise ~ ARW * sqrt(rate); averaged over N samples.
      const double sigma = cfg_.ekf.gyroArw * std::sqrt(100.0) / std::sqrt(double(statN_)) + 1e-4;
      ekf_.updateZeroRate(static_cast<real>(statSum_ / statN_), static_cast<real>(sigma));
      statSince_ = t;
      statSum_ = 0;
      statN_ = 0;
    }
  } else {
    statSince_ = -1;
  }
}

bool Autopilot::obstacleInCorridor(double* nearest) const {
  double best = 1e9;
  bool any = false;
  for (int i = 0; i < nTargets_; ++i) {
    const double x = targets_[i].range * std::cos(targets_[i].bearing);
    const double y = targets_[i].range * std::sin(targets_[i].bearing);
    if (x > 0 && std::fabs(y) < cfg_.corridorHalfWidth + 0.15 * x) {  // widening corridor for turns
      best = std::min(best, x);
      any = true;
    }
  }
  *nearest = best;
  return any;
}

AutopilotOutput Autopilot::step(double t, double wheelAngle, double pedalPos) {
  AutopilotOutput out;
  const double dt = lastT_ < 0 ? 0.01 : std::clamp(t - lastT_, 1e-4, 0.1);
  lastT_ = t;
  if (ekf_.initialised()) ekf_.predict({static_cast<real>(gyro_), static_cast<real>(wheel_)}, t);
  stationaryBiasUpdate(t);

  // Radar data older than 0.3 s counts as "unknown": treat as an obstacle (fail-safe).
  const bool radarStale = (t - radarT_) > 0.3;

  double steerCmd = 0, speedCmd = 0;
  bool wantMotion = false, wantBlades = false;

  switch (mode_) {
    case Mode::Idle:
    case Mode::Done:
      break;
    case Mode::Align: {
      if (!haveGnss_ || lastGnss_.fix != GnssFix::Fixed) break;
      const Vec2 g{lastGnss_.e, lastGnss_.n};
      if (!alignStarted_) {
        alignStart_ = g;
        alignStarted_ = true;
      }
      double nearest;
      const bool obst = obstacleInCorridor(&nearest) && nearest < cfg_.obstacleStop;
      if (obst || radarStale || !safety_.armed) break;
      steerCmd = 0;
      speedCmd = cfg_.alignSpeed;
      wantMotion = true;
      const Vec2 d = g - alignStart_;
      if (norm(d) >= cfg_.alignDistance) {
        const double h = std::atan2(d.y, d.x);
        const double c = std::cos(h), s = std::sin(h);
        const double lx = cfg_.ekf.leverX, ly = cfg_.ekf.leverY;
        ekf_.init(static_cast<real>(g.x - (c * lx - s * ly)), static_cast<real>(g.y - (s * lx + c * ly)),
                  static_cast<real>(h), static_cast<real>(lastGnss_.sigma * 2),
                  static_cast<real>(std::atan2(4 * lastGnss_.sigma, norm(d))), t);
        tracker_.resumeAt(0);
        mode_ = Mode::Auto;
      }
      break;
    }
    case Mode::Auto:
    case Mode::Paused: {
      const Pose2 p = pose();
      const double v = ekf_.speed();
      TrackerOutput tr = tracker_.update(p, v);
      out.xte = tr.xte;
      out.headingErr = tr.headingErr;
      out.progress = tr.progress;
      out.target = tr.target;
      if (tr.done) {
        mode_ = Mode::Done;
        break;
      }
      steerCmd = tr.steer;
      double vLim = tr.speed;

      // Geofence on the rear axle and on the front of the machine (deck front edge).
      if (fence_) {
        const auto& P = ekf_.P();
        const double lf = 1.7;
        const double c = std::cos(p.heading), s = std::sin(p.heading);
        const Vec2 front = p.p + Vec2{c, s} * lf;
        // Covariance of the front point: J P J' with J = [I, d(front)/d(psi)].
        const double jx = -s * lf, jy = c * lf;
        const double fxx = P(0, 0) + 2 * jx * P(0, 2) + jx * jx * P(2, 2);
        const double fyy = P(1, 1) + 2 * jy * P(1, 2) + jy * jy * P(2, 2);
        const double fxy = P(0, 1) + jx * P(1, 2) + jy * P(0, 2) + jx * jy * P(2, 2);
        GeofenceStatus a = assessGeofence(*fence_, p.p, P(0, 0), P(0, 1), P(1, 1), cfg_.fence);
        GeofenceStatus b = assessGeofence(*fence_, front, fxx, fxy, fyy, cfg_.fence);
        const GeofenceStatus& w = a.distance < b.distance ? a : b;
        out.fenceDistance = w.distance;
        out.fencePOut = std::max(a.pOutside, b.pOutside);
        out.fenceSpeedLimit = std::min(a.speedLimit, b.speedLimit);
        if (a.breach || b.breach) {
          fault_ |= kFaultGeofence;
          mode_ = Mode::Fault;
          break;
        }
        vLim = std::min(vLim, out.fenceSpeedLimit);
      }

      // Positioning quality.
      const double sig = positionSigma();
      if (sig > cfg_.gnssDegradedSigma) pause_ |= kPauseGnss;
      else if (sig < cfg_.gnssResumeSigma) pause_ &= static_cast<uint16_t>(~kPauseGnss);

      // Obstacles.
      double nearest = 1e9;
      const bool obst = obstacleInCorridor(&nearest) || radarStale;
      if (radarStale) nearest = 0;
      if (obst && nearest < cfg_.obstacleStop) {
        pause_ |= kPauseObstacle;
        lastObstacleT_ = t;
      } else if ((pause_ & kPauseObstacle) && t - lastObstacleT_ > cfg_.obstacleClearTime) {
        pause_ &= static_cast<uint16_t>(~kPauseObstacle);
      }
      if (obst && nearest < cfg_.obstacleSlow) {
        const double k = std::clamp((nearest - cfg_.obstacleStop) / (cfg_.obstacleSlow - cfg_.obstacleStop), 0.0, 1.0);
        vLim *= 0.3 + 0.7 * k;
      }

      if (tr.lost) pause_ |= kPauseLost;
      if (!safety_.armed) pause_ |= kPauseSafety;
      else pause_ &= static_cast<uint16_t>(~kPauseSafety);

      // Steering health: sustained large error while moving means stall or disconnection.
      if (safety_.motionPermitted && std::fabs(v) > 0.2 && std::fabs(steerCmd - wheelAngle) > cfg_.steerFaultError) {
        if (steerErrSince_ < 0) steerErrSince_ = t;
        if (t - steerErrSince_ > cfg_.steerFaultTime) {
          fault_ |= kFaultSteering;
          mode_ = Mode::Fault;
          break;
        }
      } else {
        steerErrSince_ = -1;
      }

      if (pause_) {
        mode_ = Mode::Paused;
        speedCmd = 0;
      } else {
        mode_ = Mode::Auto;
        speedCmd = vLim;
        wantMotion = true;
        wantBlades = tr.cutting;
      }
      break;
    }
    case Mode::Fault:
      break;
  }

  out.mode = mode_;
  out.pause = pause_;
  out.fault = fault_;
  out.reqStop = mode_ == Mode::Fault;
  out.reqMotion = wantMotion && !out.reqStop;
  out.reqBlades = wantBlades && out.reqMotion;
  out.steerCmd = steerCmd;
  out.speedCmd = speedCmd;

  // Inner loops. Steering servo runs whenever the drive is powered, so the wheels hold position.
  if (safety_.armed && mode_ != Mode::Idle && mode_ != Mode::Fault) {
    out.steerDuty = steerPid_.update(steerCmd, wheelAngle, dt);
  } else {
    steerPid_.reset(wheelAngle, 0);
    out.steerDuty = 0;
  }
  double pedalTarget = 0;
  if (out.reqMotion && safety_.motionPermitted) {
    pedalTarget = speedCtl_.update(speedCmd, wheel_, dt);
  } else {
    speedCtl_.reset();
  }
  out.pedalCmd = pedalTarget;
  if (safety_.armed) {
    out.pedalDuty = pedalPid_.update(pedalTarget, pedalPos, dt);
  } else {
    pedalPid_.reset(pedalPos, 0);
    out.pedalDuty = 0;
  }
  return out;
}

}  // namespace furrow
