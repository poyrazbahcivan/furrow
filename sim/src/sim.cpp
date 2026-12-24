#include "furrow_sim/sim.hpp"

#include <algorithm>
#include <cmath>

namespace furrow::sim {
namespace {
constexpr double kPhysDt = 0.001;
constexpr double kG = 9.81;

AutopilotConfig makeConfig(const Scenario& s) {
  AutopilotConfig c;
  c.geom.wheelbase = s.vehicle.wheelbase;
  c.geom.maxSteer = s.vehicle.maxSteer;
  c.geom.maxSteerRate = s.vehicle.steerRateMax;
  c.tracker.type = s.tracker;
  c.dualAntenna = s.dualAntenna;
  c.ekf.leverX = static_cast<real>(s.sensors.leverX);
  c.ekf.leverY = static_cast<real>(s.sensors.leverY);
  c.speed.pedalPerMps = 1.0 / s.vehicle.hydroGain;
  c.speed.deadband = s.vehicle.hydroDeadband;
  return c;
}
}  // namespace

bool Simulator::inCanopy(Vec2 p, bool* dense) const {
  for (const auto& c : sc_.canopies)
    if (pointInRing(c.ring, p)) {
      *dense = c.dense;
      return true;
    }
  return false;
}

Simulator::Simulator(const Scenario& s) : sc_(s), vp_(s.vehicle), sp_(s.sensors), rng_(s.seed), ap_(makeConfig(s)) {
  std::sort(sc_.events.begin(), sc_.events.end(), [](const Event& a, const Event& b) { return a.t < b.t; });
  if (sc_.randomise) {
    // Parameter uncertainty for Monte Carlo (1-sigma values, clipped to plausible ranges).
    auto jitter = [&](double& v, double rel) { v *= std::max(0.5, 1 + rel * gauss()); };
    jitter(vp_.hydroGain, 0.08);
    jitter(vp_.hydroTau, 0.20);
    jitter(vp_.steerRateMax, 0.10);
    jitter(vp_.steerBacklash, 0.40);
    jitter(vp_.understeer, 0.50);
    jitter(vp_.lateralSlipSigma, 0.40);
    jitter(vp_.hydroDeadband, 0.20);
    vp_.tyreRadiusErr = 0.015 * gauss();
    jitter(sp_.gnssLatency, 0.25);
  }
  gyroBias_ = sp_.gyroBiasSigma * gauss();
  gyroScale_ = 1 + sp_.gyroScaleSigma * gauss();

  // Plan with the core planner, exactly as the ground station / firmware would.
  plan_ = planCoverage(sc_.lawn, sc_.noGo, sc_.coverage, sc_.start);
  m_.plan = plan_.stats;
  m_.mowableArea = plan_.stats.mowableArea;
  {
    auto f = offsetRegions({sc_.lawn}, sc_.fenceMargin);
    fence_ = f.empty() ? sc_.lawn : f.front();
  }
  ap_.setMission(&plan_.path, &fence_);

  x_ = sc_.start.p.x;
  y_ = sc_.start.p.y;
  psi_ = sc_.start.heading;

  fs_default_config(&fsCfg_);
  fsCfg_.deadman_required = sc_.deadmanRequired;
  fs_init(&fs_);

  // Coverage raster over the lawn bounding box (+1 m).
  double xmin = 1e18, ymin = 1e18, xmax = -1e18, ymax = -1e18;
  for (auto v : sc_.lawn.outer) {
    xmin = std::min(xmin, v.x); xmax = std::max(xmax, v.x);
    ymin = std::min(ymin, v.y); ymax = std::max(ymax, v.y);
  }
  covOrigin_ = {xmin - 1, ymin - 1};
  covW_ = static_cast<int>((xmax - xmin + 2) / covCell_) + 1;
  covH_ = static_cast<int>((ymax - ymin + 2) / covCell_) + 1;
  cov_.assign(size_t(covW_) * covH_, 0);
  covT_.assign(size_t(covW_) * covH_, -1e9f);
  if (plan_.path.empty()) {
    done_ = true;
    m_.endReason = "plan failed: " + plan_.error;
  }
}

void Simulator::paintDeck(Vec2 a, Vec2 b) {
  // Mark cells whose centre lies within half the deck width of segment ab. A cell counts as cut
  // again (double cut) only if it was last cut more than 3 s ago, i.e. by a different pass.
  const double h = vp_.deckWidth / 2;
  const int x0 = std::max(0, int((std::min(a.x, b.x) - h - covOrigin_.x) / covCell_));
  const int x1 = std::min(covW_ - 1, int((std::max(a.x, b.x) + h - covOrigin_.x) / covCell_));
  const int y0 = std::max(0, int((std::min(a.y, b.y) - h - covOrigin_.y) / covCell_));
  const int y1 = std::min(covH_ - 1, int((std::max(a.y, b.y) + h - covOrigin_.y) / covCell_));
  for (int yy = y0; yy <= y1; ++yy)
    for (int xx = x0; xx <= x1; ++xx) {
      const Vec2 c{covOrigin_.x + (xx + 0.5) * covCell_, covOrigin_.y + (yy + 0.5) * covCell_};
      if (segmentDistance(a, b, c) > h) continue;
      const size_t k = size_t(yy) * covW_ + xx;
      if (cov_[k] == 0 || t_ - covT_[k] > 3.0) {
        if (cov_[k] < 250) ++cov_[k];
      }
      covT_[k] = float(t_);
    }
}

void Simulator::physicsStep(double dt) {
  const bool driveOn = fsOut_.drive_a && fsOut_.drive_b;
  // Pedal actuator and latch. The latch only re-engages at neutral, so re-arming cannot lurch.
  if (driveOn) actuatorPos_ = std::clamp(actuatorPos_ + apOut_.pedalDuty * vp_.pedalRateMax * dt, -1.0, 1.0);
  if (!fsOut_.pedal_hold) coupled_ = false;
  else if (!coupled_ && std::fabs(actuatorPos_ - pedalPos_) < 0.03 && std::fabs(pedalPos_) < 0.05) coupled_ = true;
  if (coupled_) pedalPos_ = actuatorPos_;
  else pedalPos_ -= pedalPos_ * std::min(1.0, dt / vp_.pedalReturnTau);

  // OEM interlock: with the seat emulation off, the engine is killed (operator restarts it).
  engineOn_ = fsOut_.seat_emulate;
  // Hydrostatic transmission.
  double vTarget = 0;
  if (engineOn_) {
    const double p = pedalPos_;
    const double eff = std::fabs(p) <= vp_.hydroDeadband ? 0 : p - std::copysign(vp_.hydroDeadband, p);
    vTarget = std::clamp(eff * vp_.hydroGain, -vp_.vMaxRev, vp_.vMaxFwd);
  }
  // Slope: hydrostatic drives hold speed well; small creep along the fall line.
  const double alongSlope = vp_.wheelbase > 0 ? (sc_.slopeX * std::cos(psi_) + sc_.slopeY * std::sin(psi_)) : 0;
  v_ += (vTarget - v_) * std::min(1.0, dt / vp_.hydroTau);
  v_ -= 0.05 * kG * alongSlope * dt * (engineOn_ ? 0.2 : 0.0);

  // Steering column motor with first-order dynamics, reduced authority at standstill, backlash.
  double rateCmd = 0;
  if (driveOn) {
    const double auth = vp_.steerStaticFactor + (1 - vp_.steerStaticFactor) * std::min(1.0, std::fabs(v_) / 0.5);
    rateCmd = std::clamp(apOut_.steerDuty, -1.0, 1.0) * vp_.steerRateMax * auth;
  }
  motorRate_ += (rateCmd - motorRate_) * std::min(1.0, dt / vp_.steerMotorTau);
  columnAngle_ = std::clamp(columnAngle_ + motorRate_ * dt, -vp_.maxSteer - vp_.steerBacklash, vp_.maxSteer + vp_.steerBacklash);
  const double half = vp_.steerBacklash / 2;
  if (columnAngle_ - wheelAngle_ > half) wheelAngle_ = columnAngle_ - half;
  if (wheelAngle_ - columnAngle_ > half) wheelAngle_ = columnAngle_ + half;
  wheelAngle_ = std::clamp(wheelAngle_, -vp_.maxSteer, vp_.maxSteer);

  // Planar kinematics with understeer and correlated lateral slip (worse across a slope).
  const double r = v_ * std::tan(wheelAngle_) / (vp_.wheelbase * (1 + vp_.understeer * v_ * v_));
  const double crossSlope = -sc_.slopeX * std::sin(psi_) + sc_.slopeY * std::cos(psi_);
  const double a = dt / vp_.lateralSlipTau;
  slipLat_ += -a * slipLat_ + vp_.lateralSlipSigma * std::sqrt(2 * a) * gauss() * std::min(1.0, std::fabs(v_) / 0.5);
  const double lat = slipLat_ - 0.08 * crossSlope * std::fabs(v_);
  x_ += (v_ * std::cos(psi_) - lat * std::sin(psi_)) * dt;
  y_ += (v_ * std::sin(psi_) + lat * std::cos(psi_)) * dt;
  psi_ = wrapAngle(psi_ + r * dt);
  m_.distance += std::fabs(v_) * dt;
  wheelTravel_ += std::fabs(v_) * (1 + vp_.longSlip) * dt / (1 + vp_.tyreRadiusErr);

  // Blades (PTO) with spin-up.
  const bool pto = fsOut_.pto && engineOn_;
  if (pto && bladeOnTime_ < 0) bladeOnTime_ = t_;
  if (!pto) bladeOnTime_ = -1;
  bladesSpinning_ = pto && (t_ - bladeOnTime_) >= vp_.bladeSpinUp;

  // Gyro truth.
  gyroBias_ += sp_.gyroBiasRw * std::sqrt(dt) * gauss();
  (void)r;
}

void Simulator::sensorsAndControl() {
  // ---- Events ----
  while (nextEvent_ < sc_.events.size() && sc_.events[nextEvent_].t <= t_) {
    const Event& e = sc_.events[nextEvent_++];
    if (e.type == "estop") { estopPressed_ = true; stopWatch_ = {t_, m_.distance, true}; }
    else if (e.type == "estop_release") estopPressed_ = false;
    else if (e.type == "remote_loss") { remoteLost_ = true; remoteLostAt_ = t_; stopWatch_ = {t_, m_.distance, true}; }
    else if (e.type == "remote_restore") remoteLost_ = false;
    else if (e.type == "app_hang") { appHung_ = true; stopWatch_ = {t_, m_.distance, true}; }
    else if (e.type == "operator_pause") ap_.pause();
    else if (e.type == "operator_resume") ap_.resume();
    else if (e.type == "ack") ackPulse_ = true;
  }

  // ---- Wheel tooth sensor (period measurement) ----
  const double arc = 2 * kPi * vp_.tyreRadius / vp_.toothCount;
  const long tooth = static_cast<long>(wheelTravel_ / arc);
  if (tooth != lastTooth_) {
    if (lastToothT_ > 0) wheelMeas_ = arc * double(tooth - lastTooth_) / (t_ - lastToothT_);
    lastToothT_ = t_;
    lastTooth_ = tooth;
  } else if (lastToothT_ > 0 && t_ - lastToothT_ > 0.3) {
    wheelMeas_ = 0;
  }
  const double sign = pedalPos_ < -vp_.hydroDeadband ? -1.0 : 1.0;  // direction from pedal side

  // ---- Control loop at 100 Hz ----
  if (t_ + 1e-9 >= nextCtl_) {
    nextCtl_ += 0.01;
    // IMU
    const double rTrue = v_ * std::tan(wheelAngle_) / (vp_.wheelbase * (1 + vp_.understeer * v_ * v_));
    const double vib = bladesSpinning_ ? sp_.vibrationFactor : 1.0;
    const double gyro = rTrue * gyroScale_ + gyroBias_ + vib * sp_.gyroArw * std::sqrt(100.0) * gauss();
    ap_.onImu(t_, gyro);
    ap_.onWheelSpeed(t_, sign * wheelMeas_);
    // GNSS arrivals
    for (size_t i = 0; i < gnssQueue_.size();) {
      if (gnssQueue_[i].tArrive <= t_) {
        ap_.onGnss(gnssQueue_[i].s);
        gnssQueue_.erase(gnssQueue_.begin() + long(i));
      } else {
        ++i;
      }
    }
    SafetyStatus ss;
    ss.armed = fsOut_.state == FS_ARMED;
    ss.motionPermitted = fsOut_.pedal_hold;
    ss.bladesPermitted = fsOut_.pto;
    ap_.onSafety(ss);
    if (!appHung_) {
      apOut_ = ap_.step(t_, wheelAngle_, actuatorPos_);
      lastAppFrame_ = t_;
    }
  }

  // ---- GNSS sampling (10 Hz) with correlated error, canopy degradation, latency ----
  if (t_ + 1e-9 >= nextGnss_) {
    nextGnss_ += 1.0 / sp_.gnssRate;
    const Vec2 ant = Vec2{x_, y_} + rotate(Vec2{sp_.leverX, sp_.leverY}, psi_);
    bool dense = false;
    const bool canopy = inCanopy(ant, &dense);
    GnssSample g;
    g.tMeas = t_;
    if (canopy && dense) {
      g.fix = GnssFix::None;
      lastFixed_ = false;
    } else {
      const double sig = canopy ? sp_.floatSigma : sp_.fixSigma;
      const double cs = canopy ? sp_.floatCorrSigma : sp_.fixCorrSigma;
      const double tau = canopy ? sp_.floatCorrTau : sp_.fixCorrTau;
      const double a = (1.0 / sp_.gnssRate) / tau;
      Vec2& corr = canopy ? gnssCorrFloat_ : gnssCorr_;
      corr.x += -a * corr.x + cs * std::sqrt(2 * a) * gauss();
      corr.y += -a * corr.y + cs * std::sqrt(2 * a) * gauss();
      g.e = ant.x + corr.x + sig * gauss();
      g.n = ant.y + corr.y + sig * gauss();
      g.fix = canopy ? GnssFix::Float : GnssFix::Fixed;
      lastFixed_ = !canopy;
      // Receiver-reported sigma: honest for fix, optimistic by 2x in float (typical of receivers).
      g.sigma = canopy ? std::hypot(sig, cs) / 2 : std::hypot(sig, cs);
      if (!canopy && sc_.dualAntenna) {
        g.hasHeading = true;
        g.headingSigma = std::sqrt(2.0) * sp_.carrierSigma / sp_.antennaBaseline;
        g.heading = wrapAngle(psi_ + g.headingSigma * gauss());
      }
    }
    gnssQueue_.push_back({t_ + sp_.gnssLatency, g});
  }

  // ---- Radar (20 Hz) ----
  if (t_ + 1e-9 >= nextRadar_) {
    nextRadar_ += 1.0 / sp_.radarRate;
    RadarTarget tg[16];
    int n = 0;
    const Vec2 sensor = Vec2{x_, y_} + unit(psi_) * vp_.bumperOffset;
    for (const auto& o : sc_.obstacles) {
      if (t_ < o.t0 || t_ > o.t1) continue;
      const Vec2 op = o.p + o.v * (t_ - o.t0);
      const Vec2 d = op - sensor;
      const double range = norm(d) - o.r;
      const double bearing = wrapAngle(std::atan2(d.y, d.x) - psi_);
      if (range < sp_.radarMinRange || range > sp_.radarMaxRange || std::fabs(bearing) > sp_.radarFov) continue;
      if (u01_(rng_) > sp_.radarPd) continue;
      if (n < 16) tg[n++] = {range + sp_.radarRangeSigma * gauss(), bearing + sp_.radarBearingSigma * gauss()};
    }
    if (u01_(rng_) < sp_.radarFalseRate && n < 16)
      tg[n++] = {sp_.radarMinRange + u01_(rng_) * 5, (u01_(rng_) - 0.5) * 2 * sp_.radarFov};
    ap_.onRadar(t_, tg, n);
  }

  // ---- Safety supervisor inputs (1 kHz), with the operator's scripted actions ----
  const Vec2 p{x_, y_};
  bool bump = false;
  const Vec2 bumperL = p + rotate(Vec2{vp_.bumperOffset, vp_.halfWidth}, psi_);
  const Vec2 bumperR = p + rotate(Vec2{vp_.bumperOffset, -vp_.halfWidth}, psi_);
  for (const auto& o : sc_.obstacles) {
    if (t_ < o.t0 || t_ > o.t1) continue;
    const Vec2 op = o.p + o.v * (t_ - o.t0);
    if (segmentDistance(bumperL, bumperR, op) < o.r) bump = true;
  }
  const double tilt = std::atan(std::hypot(sc_.slopeX, sc_.slopeY)) * 180 / kPi;
  fsIn_.estop_a = fsIn_.estop_b = !estopPressed_;
  fsIn_.bumper = bump;
  fsIn_.remote_estop = false;
  // Heartbeat age grows from the last frame, so the 300 ms link timeout is part of the stop.
  fsIn_.remote_hb_age_ms = remoteLost_ ? static_cast<uint16_t>(std::min(60000.0, 50 + (t_ - remoteLostAt_) * 1000)) : 50;
  fsIn_.remote_deadman = true;
  fsIn_.app_hb_age_ms = static_cast<uint16_t>(std::min(60000.0, (t_ - lastAppFrame_) * 1000));
  fsIn_.app_req_motion = apOut_.reqMotion;
  fsIn_.app_req_blades = apOut_.reqBlades;
  fsIn_.app_req_stop = apOut_.reqStop;
  fsIn_.fb_drive_a = fsIn_.fb_drive_b = fs_.cmd_drive;  // healthy relays
  fsIn_.tilt_mdeg = static_cast<int32_t>(tilt * 1000);
  fsIn_.supply_mv = 12900;
  // Operator arms once at t = 0.5 s after the self test, and acknowledges on "ack" events.
  const bool armPress = (t_ > 0.5 && t_ < 0.55) || ackPulse_;
  fsIn_.reset_btn = armPress;
  fsIn_.remote_arm = false;
  if (ackPulse_) {
    if (ackT_ < 0) ackT_ = t_;
    if (t_ - ackT_ > 0.05) { ackPulse_ = false; ackT_ = -1; }
  }
  fs_step(&fs_, &fsCfg_, &fsIn_, 1, &fsOut_);
}

bool Simulator::advance(double seconds) {
  const double tEnd = t_ + seconds;
  while (!done_ && t_ < tEnd) {
    sensorsAndControl();
    physicsStep(kPhysDt);
    t_ += kPhysDt;

    // Paint the deck at 50 Hz.
    if (t_ >= nextPaint_) {
      nextPaint_ += 0.02;
      const Vec2 deck = Vec2{x_, y_} + unit(psi_) * vp_.deckOffset;
      if (bladesSpinning_ && haveLastDeck_) paintDeck(lastDeck_, deck);
      lastDeck_ = deck;
      haveLastDeck_ = true;
    }

    // Bookkeeping at 100 Hz.
    if (std::fmod(t_ + 1e-7, 0.01) < kPhysDt) {
      const Pose2 est = ap_.pose();
      if (ap_.ekf().initialised()) {
        const double ex = est.p.x - x_, ey = est.p.y - y_;
        const double eh = wrapAngle(est.heading - psi_);
        posErr2_ += ex * ex + ey * ey;
        headErr2_ += eh * eh;
        m_.posErrMax = std::max(m_.posErrMax, std::hypot(ex, ey));
        const auto& P = ap_.ekf().P();
        const double a = P(0, 0), b = P(0, 1), c = P(1, 1);
        const double det = a * c - b * b;
        const double nn = det > 0 ? (c * ex * ex - 2 * b * ex * ey + a * ey * ey) / det : 0;
        nees_ += nn;
        ++estN_;
        if (lastFixed_) { neesF_ += nn; errF_ += ex * ex + ey * ey; ++nF_; }
        else { neesD_ += nn; errD_ += ex * ex + ey * ey; ++nD_; }
      }
      // Swath tracking error from truth.
      if (apOut_.mode == Mode::Auto && !ap_.detouring() && !plan_.path.empty()) {
        Projection pr = plan_.path.project({x_, y_}, plan_.path.indexAt(apOut_.progress), 3.0);
        const auto& pt = plan_.path.pts[pr.idx];
        if ((pt.flags & kFlagSwath) && std::fabs(v_) > 0.3) swathXte_.push_back(std::fabs(pr.lateral));
      }
      // Fence excursion of the body corners and obstacle clearance.
      const Vec2 p{x_, y_};
      const Vec2 corners[4] = {p + rotate(Vec2{vp_.bumperOffset, vp_.halfWidth}, psi_),
                               p + rotate(Vec2{vp_.bumperOffset, -vp_.halfWidth}, psi_),
                               p + rotate(Vec2{-vp_.rearOverhang, vp_.halfWidth}, psi_),
                               p + rotate(Vec2{-vp_.rearOverhang, -vp_.halfWidth}, psi_)};
      for (auto c : corners) m_.maxFenceExcursion = std::max(m_.maxFenceExcursion, -signedDistance(sc_.lawn, c).d);
      for (const auto& o : sc_.obstacles) {
        if (t_ < o.t0 || t_ > o.t1) continue;
        const Vec2 op = o.p + o.v * (t_ - o.t0);
        // Distance from obstacle centre to the body rectangle.
        const Vec2 local = rotate(op - p, -psi_);
        const double dx = std::max({-vp_.rearOverhang - local.x, 0.0, local.x - vp_.bumperOffset});
        const double dy = std::max(0.0, std::fabs(local.y) - vp_.halfWidth);
        const double clear = std::hypot(dx, dy) - o.r;
        m_.minObstacleClearance = std::min(m_.minObstacleClearance, clear);
        if (clear < 0) ++m_.collisions;
      }
      // Count pause/fault transitions.
      if ((apOut_.pause & kPauseObstacle) && !(prevPause_ & kPauseObstacle)) ++m_.pausesObstacle;
      if ((apOut_.pause & kPauseGnss) && !(prevPause_ & kPauseGnss)) ++m_.pausesGnss;
      if (apOut_.mode == Mode::Fault && prevMode_ != uint8_t(Mode::Fault)) {
        ++m_.faults;
        if (m_.firstFaultT < 0) { m_.firstFault = apOut_.fault; m_.firstFaultT = t_; }
      }
      if (fsOut_.state == FS_STOPPED && prevFsState_ != FS_STOPPED) {
        ++m_.safetyStops;
        if (m_.firstSafetyT < 0) { m_.firstSafetyCauses = fsOut_.causes; m_.firstSafetyT = t_; }
      }
      prevPause_ = apOut_.pause;
      prevMode_ = uint8_t(apOut_.mode);
      prevFsState_ = fsOut_.state;
      if (stopWatch_.active && std::fabs(v_) < 0.02) {
        m_.stopTimes.push_back(t_ - stopWatch_.t0);
        m_.stopDistances.push_back(m_.distance - stopWatch_.d0);
        stopWatch_.active = false;
      }
    }
    // Trajectory log at 10 Hz.
    if (t_ >= nextLog_) {
      nextLog_ += 0.1;
      const Pose2 est = ap_.pose();
      traj_.push_back({float(t_), float(x_), float(y_), float(psi_), float(est.p.x), float(est.p.y), float(est.heading),
                       float(v_), float(wheelAngle_), float(apOut_.xte), uint8_t(apOut_.mode),
                       uint8_t(bladesSpinning_ ? 1 : 0), fsOut_.state, apOut_.pause, uint8_t(ap_.detouring() ? 1 : 0)});
    }
    // Start the mission once armed.
    if (ap_.mode() == Mode::Idle && fsOut_.state == FS_ARMED && t_ > 0.6 && !m_.completed && m_.endReason.empty())
      ap_.start();
    if (ap_.mode() == Mode::Done) {
      m_.completed = true;
      m_.endReason = "completed";
      done_ = true;
    }
    if (t_ >= sc_.duration) {
      m_.endReason = m_.endReason.empty() ? "time limit" : m_.endReason;
      done_ = true;
    }
  }
  if (done_) finalise();
  return !done_;
}

void Simulator::runToEnd() {
  while (advance(60)) {
  }
}

void Simulator::finalise() {
  m_.time = t_;
  // Coverage over the mowable area, double-cut fraction and cut area outside the lawn.
  long in = 0, cut = 0, outsideCut = 0, twice = 0;
  for (int yy = 0; yy < covH_; ++yy)
    for (int xx = 0; xx < covW_; ++xx) {
      const Vec2 c{covOrigin_.x + (xx + 0.5) * covCell_, covOrigin_.y + (yy + 0.5) * covCell_};
      const uint8_t v = cov_[size_t(yy) * covW_ + xx];
      bool mowable = false;
      for (const auto& r : plan_.mowable) mowable |= pointInRegion(r, c);
      if (mowable) {
        ++in;
        cut += v > 0;
        twice += v > 1;
      } else if (v > 0 && !pointInRegion(sc_.lawn, c)) {
        ++outsideCut;
      }
    }
  const double cellA = covCell_ * covCell_;
  m_.coverage = in ? double(cut) / double(in) : 0;
  m_.missedArea = double(in - cut) * cellA;
  m_.cutOutsideArea = double(outsideCut) * cellA;
  m_.doubleCutFraction = cut ? double(twice) / double(cut) : 0;
  if (!swathXte_.empty()) {
    double s2 = 0;
    for (double e : swathXte_) s2 += e * e;
    m_.xteRms = std::sqrt(s2 / double(swathXte_.size()));
    std::vector<double> v = swathXte_;
    std::sort(v.begin(), v.end());
    m_.xteP95 = v[size_t(0.95 * double(v.size() - 1))];
    m_.xteMax = v.back();
  }
  if (estN_) {
    m_.posErrRms = std::sqrt(posErr2_ / double(estN_));
    m_.headErrRms = std::sqrt(headErr2_ / double(estN_));
    m_.neesMean = nees_ / double(estN_);
    if (nF_) { m_.neesFixed = neesF_ / double(nF_); m_.posErrRmsFixed = std::sqrt(errF_ / double(nF_)); }
    if (nD_) { m_.neesDegraded = neesD_ / double(nD_); m_.posErrRmsDegraded = std::sqrt(errD_ / double(nD_)); }
    m_.degradedTime = double(nD_) * 0.01;
  }
}

const Metrics& Simulator::metrics() { return m_; }

}  // namespace furrow::sim
