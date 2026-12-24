#include "furrow/autopilot.hpp"

#include <algorithm>
#include <cmath>

#include "furrow/dubins.hpp"

namespace furrow {

namespace {
// Detours are slow, tight manoeuvres next to a known obstacle: always pure pursuit, which degrades
// gracefully with steering lag (Stanley's front-axle error term does not).
TrackerParams detourTrackerParams(TrackerParams p) {
  p.type = TrackerType::PurePursuit;
  return p;
}
}  // namespace

Autopilot::Autopilot(const AutopilotConfig& c)
    : cfg_(c), ekf_(c.ekf), tracker_(c.geom, c.tracker), speedCtl_(c.speed), steerPid_(c.steerServo),
      pedalPid_(c.pedalServo), detourTracker_(c.geom, detourTrackerParams(c.tracker)) {}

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
  // Float/single solutions under canopy carry decimetre biases. Calibrated odometry + gyro drift
  // ~2 % of distance, so while the dead-reckoned uncertainty is still small we coast on it and
  // only fall back to the degraded solution once dead reckoning is worse than it.
  if (g.fix != GnssFix::Fixed && positionSigma() < cfg_.gnssDegradedSigma) return;
  ekf_.updatePosition(static_cast<real>(g.e), static_cast<real>(g.n), static_cast<real>(g.sigma), g.tMeas, int(g.fix));
  if (g.hasHeading && g.fix == GnssFix::Fixed)
    ekf_.updateHeading(static_cast<real>(g.heading), static_cast<real>(g.headingSigma), g.tMeas);
}

void Autopilot::onRadar(double t, const RadarTarget* targets, int n) {
  nTargets_ = std::min(n, 16);
  for (int i = 0; i < nTargets_; ++i) targets_[i] = targets[i];
  radarT_ = t;
  ++radarFrames_;
  if (ekf_.initialised()) updateTracks(t);
}

void Autopilot::updateTracks(double t) {
  const Pose2 p = pose();
  for (int k = 0; k < nTracks_; ++k) tracks_[k].hist = static_cast<uint8_t>(tracks_[k].hist << 1);
  for (int i = 0; i < nTargets_; ++i) {
    if (targets_[i].range > cfg_.trackMaxRange) continue;
    const double x = targets_[i].range * std::cos(targets_[i].bearing);
    const double y = targets_[i].range * std::sin(targets_[i].bearing);
    const Vec2 w = p.p + rotate(Vec2{cfg_.radarOffset + x, y}, p.heading);
    int best = -1;
    double bd = cfg_.trackGate;
    for (int k = 0; k < nTracks_; ++k) {
      const double d = norm(w - tracks_[k].p);
      if (d < bd) { bd = d; best = k; }
    }
    if (best < 0) {
      if (nTracks_ == 32) {  // evict the stalest unconfirmed (or stalest) track
        int ev = 0;
        for (int k = 1; k < 32; ++k)
          if ((tracks_[k].confirmed < tracks_[ev].confirmed) ||
              (tracks_[k].confirmed == tracks_[ev].confirmed && tracks_[k].lastSeen < tracks_[ev].lastSeen))
            ev = k;
        best = ev;
      } else {
        best = nTracks_++;
      }
      tracks_[best] = Track{w, 0, false, t};
    }
    Track& tr = tracks_[best];
    if (!(tr.hist & 1)) {
      tr.p = tr.p + (w - tr.p) * 0.3;  // smooth the position estimate
      tr.hist |= 1;
    }
    tr.lastSeen = t;
    int hits = 0;
    for (int b = 0; b < cfg_.radarConfirmN; ++b) hits += (tr.hist >> b) & 1;
    if (hits >= cfg_.radarConfirmM) tr.confirmed = true;
  }
  // Drop expired tracks: unconfirmed ones once out of the M-of-N window, confirmed after the hold.
  int n = 0;
  for (int k = 0; k < nTracks_; ++k) {
    const Track& tr = tracks_[k];
    const bool keep = tr.confirmed ? (t - tr.lastSeen < cfg_.trackHold) : (tr.hist & ((1u << cfg_.radarConfirmN) - 1)) != 0;
    if (keep) tracks_[n++] = tr;
  }
  nTracks_ = n;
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

bool Autopilot::obstacleInCorridor(const Pose2& p, double* nearest, Vec2* where) const {
  // Uses confirmed world-frame tracks, so an obstacle stays known inside the radar's blind zone.
  double best = 1e9;
  bool any = false;
  const Vec2 radar = p.p + unit(p.heading) * cfg_.radarOffset;
  for (int k = 0; k < nTracks_; ++k) {
    if (!tracks_[k].confirmed) continue;
    const Vec2 w = tracks_[k].p;
    // While detouring, the obstacle being avoided is known; the detour already clears it.
    const Vec2 b = rotate(w - radar, -p.heading);  // body frame, origin at the radar
    // While detouring, the obstacle being avoided is expected close by; only a near-contact stops.
    if (detouring_ && !escaping_ && norm(w - obsWorld_) < cfg_.detourObstacleRadius + 0.6) {
      const bool contact = b.x > -cfg_.radarOffset - 0.3 && b.x < 0.6 &&
                           std::fabs(b.y) < cfg_.bodyHalfWidth + cfg_.detourObstacleRadius + 0.05;
      if (contact) {
        best = 0;
        if (where) *where = w;
        any = true;
      }
      continue;
    }
    const bool ahead = b.x >= 0 && std::fabs(b.y) < cfg_.corridorHalfWidth + 0.15 * b.x;  // widens for turns
    const bool beside = b.x < 0 && b.x > -cfg_.radarOffset - 0.3 &&
                        std::fabs(b.y) < cfg_.bodyHalfWidth + cfg_.sideClearance + cfg_.detourObstacleRadius;
    if (ahead || beside) {
      const double x = std::max(0.0, b.x);
      if (x < best) {
        best = x;
        if (where) *where = w;
      }
      any = true;
    }
  }
  *nearest = best;
  return any;
}

bool Autopilot::planTransitTo(const Pose2& from, double sTarget, const Vec2* obs, const Pose2* via) {
  const double rObs = cfg_.detourObstacleRadius;
  const double clear = rObs + cfg_.bodyHalfWidth + 0.25;  // centre-line clearance from an obstacle
  const PathPoint q = path_->at(sTarget);
  auto check = [&](const std::vector<Pose2>& samples) {
    for (const auto& sp : samples) {
      const Vec2 front = sp.p + unit(sp.heading) * cfg_.radarOffset;
      if (obs && segmentDistance(sp.p, front, *obs) < clear) return false;
      if (fence_ && (signedDistance(*fence_, sp.p).d < 0.3 || signedDistance(*fence_, front).d < 0.1)) return false;
    }
    return true;
  };
  // Shortest checked Dubins leg a -> b.
  auto leg = [&](const Pose2& a, const Pose2& b, std::vector<Pose2>& out, std::vector<double>& curv) {
    for (const auto& d : dubinsAll(a, b, cfg_.detourTurnRadius)) {
      if (d.length() > 40) break;
      curv.clear();
      out = d.sampleAll(0.1, &curv);
      if (check(out)) return true;
    }
    return false;
  };
  std::vector<Pose2> s1, s2;
  std::vector<double> c1, c2;
  const Pose2 goal{q.p, q.heading};
  if (via) {
    if (!leg(from, *via, s1, c1) || !leg(*via, goal, s2, c2)) return false;
    s1.insert(s1.end(), s2.begin() + 1, s2.end());
    c1.insert(c1.end(), c2.begin() + 1, c2.end());
  } else if (!leg(from, goal, s1, c1)) {
    return false;
  }
  detour_ = Path();
  for (size_t i = 0; i < s1.size(); ++i) detour_.append(s1[i].p, s1[i].heading, c1[i], kFlagTransit);
  SpeedLimits lim;
  lim.vTransit = 0.8;
  lim.vTurn = 0.6;
  detour_.computeSpeedProfile(lim);
  detourTracker_.setPath(&detour_);
  rejoinS_ = sTarget;
  if (obs) obsWorld_ = *obs;
  return true;
}

bool Autopilot::planDetour(const Pose2& from, Vec2 obs) {
  if (!path_) return false;
  const double clear = cfg_.detourObstacleRadius + cfg_.bodyHalfWidth + 0.25;
  const Projection po = path_->project(obs, path_->indexAt(tracker_.progress()), 12.0);
  const double sEnd = std::min(path_->length(), po.s + 18.0);
  // A Dubins path to a point straight ahead is the straight line itself, so go via a pose beside
  // the obstacle (parallel to the path), trying both sides, nearest rejoin first.
  const Vec2 n = perpLeft(unit(po.heading));
  for (double s = std::max(po.s + clear + 1.0, tracker_.progress() + 1.0); s < sEnd; s += 0.5) {
    const PathPoint q = path_->at(s);
    if (norm(q.p - obs) < clear + 0.5) continue;
    for (double side : {1.0, -1.0}) {
      const Pose2 via{obs + n * (side * (clear + 0.3)), po.heading};
      if (planTransitTo(from, s, &obs, &via)) return true;
    }
    if (planTransitTo(from, s, &obs, nullptr)) return true;
  }
  return false;
}

AutopilotOutput Autopilot::step(double t, double wheelAngle, double actuatorPos) {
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
      const bool obst = obstacleInCorridor(pose(), &nearest, nullptr) && nearest < cfg_.obstacleStop;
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
      if (detouring_ && detourTracker_.update(p, v).done) {
        detouring_ = false;
        escaping_ = false;
        skippedLength_ += 0;  // accounted when the escape was planned
        tracker_.resumeAt(rejoinS_);
      }
      TrackerOutput tr = detouring_ ? detourTracker_.update(p, v) : tracker_.update(p, v);
      if (detouring_) {
        tr.cutting = false;  // blades off while going around an obstacle
        tr.done = false;
        tr.progress = tracker_.progress();
      }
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
        const double lf = cfg_.fenceFrontOffset;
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
      const double pauseSigma = escaping_ ? cfg_.gnssEscapeSigma : cfg_.gnssDegradedSigma;
      if (sig > pauseSigma) pause_ |= kPauseGnss;
      else if (sig < cfg_.gnssResumeSigma || escaping_) pause_ &= static_cast<uint16_t>(~kPauseGnss);
      if (sig > cfg_.gnssSlowSigma) vLim = std::min(vLim, escaping_ ? 0.4 : cfg_.gnssSlowSpeed);
      if (pause_ & kPauseGnss) {
        if (gnssPauseSince_ < 0) gnssPauseSince_ = t;
        // Escape the RTK-poor zone: skip ahead to the first path point outside all known zones.
        if (!escaping_ && t - gnssPauseSince_ > cfg_.gnssEscapeWait && std::fabs(v) < 0.05 && nPoorZones_ < 64) {
          poorZones_[nPoorZones_++] = p.p;
          const double s0 = tracker_.progress();
          bool planned = false;
          for (double s = s0 + 1.0; s < path_->length() && !planned; s += 0.5) {
            const Vec2 q = path_->at(s).p;
            bool outside = true;
            for (int z = 0; z < nPoorZones_ && outside; ++z) outside = norm(q - poorZones_[z]) > cfg_.poorZoneRadius;
            if (!outside) continue;
            if (planTransitTo(p, s, nullptr)) {
              planned = true;
              skippedLength_ += s - s0;
            }
          }
          if (planned) {
            detouring_ = escaping_ = true;
            pause_ &= static_cast<uint16_t>(~(kPauseGnss | kPauseBlocked));
            gnssPauseSince_ = -1;
          }
        }
        if (gnssPauseSince_ >= 0 && t - gnssPauseSince_ > cfg_.gnssBlockedTime) pause_ |= kPauseBlocked;
      } else {
        gnssPauseSince_ = -1;
      }

      // Obstacles.
      double nearest = 1e9;
      Vec2 where;
      // Tracks are M-of-N confirmed in the world frame (see updateTracks).
      const bool obst = obstacleInCorridor(p, &nearest, &where) || radarStale;
      if (radarStale) nearest = 0;
      if (obst && nearest < cfg_.obstacleStop) {
        pause_ |= kPauseObstacle;
        lastObstacleT_ = t;
        if (obstacleSince_ < 0) obstacleSince_ = t;
        // Persistent obstacle on the path: try a curvature-bounded detour around it.
        if (!radarStale && t - obstacleSince_ > cfg_.detourWait && t - lastDetourTry_ > 3.0 && std::fabs(v) < 0.05) {
          lastDetourTry_ = t;
          if (planDetour(p, where)) {
            detouring_ = true;
            pause_ &= static_cast<uint16_t>(~(kPauseObstacle | kPauseBlocked));
            obstacleSince_ = -1;
          } else {
            pause_ |= kPauseBlocked;
          }
        }
      } else if ((pause_ & kPauseObstacle) && t - lastObstacleT_ > cfg_.obstacleClearTime) {
        pause_ &= static_cast<uint16_t>(~(kPauseObstacle | kPauseBlocked));
        obstacleSince_ = -1;
      }
      if (obst && nearest < cfg_.obstacleSlow && !(pause_ & kPauseObstacle)) {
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

      // Do not cut forward until the blades are permitted and up to speed.
      if (tr.cutting) {
        if (!safety_.bladesPermitted) bladesOnSince_ = -1;
        else if (bladesOnSince_ < 0) bladesOnSince_ = t;
        if (bladesOnSince_ < 0 || t - bladesOnSince_ < cfg_.bladeSpinUp) vLim = 0;
      } else {
        bladesOnSince_ = -1;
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
    out.pedalDuty = pedalPid_.update(pedalTarget, actuatorPos, dt);
  } else {
    pedalPid_.reset(actuatorPos, 0);
    out.pedalDuty = 0;
  }
  return out;
}

}  // namespace furrow
