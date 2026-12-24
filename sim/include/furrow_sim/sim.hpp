// Furrow vehicle simulator.
//
// Runs the real Autopilot (core/) and the real safety supervisor (core/safety, C) against a
// physical model of a hydrostatic lawn tractor with actuator dynamics and sensor error models.
// Physics at 1 kHz, safety supervisor at 1 kHz, autopilot at 100 Hz, GNSS 10 Hz with latency,
// radar 20 Hz. Everything is seeded and deterministic.
#pragma once
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "furrow/autopilot.hpp"
#include "furrow/coverage.hpp"
extern "C" {
#include "furrow_safety.h"
}

namespace furrow::sim {

struct VehicleParams {
  double wheelbase = 1.22;       // m
  double deckOffset = 0.62;      // deck centre ahead of the rear axle (m)
  double deckWidth = 1.07;       // m (42 in)
  double bumperOffset = 1.45;    // front bumper ahead of the rear axle (m)
  double rearOverhang = 0.30;    // m
  double halfWidth = 0.62;       // body half width incl. deck (m)
  // Hydrostatic drive
  double hydroDeadband = 0.08;   // pedal fraction
  double hydroGain = 2.75;       // m/s per pedal fraction beyond the deadband
  double vMaxFwd = 2.45, vMaxRev = 1.2;  // m/s (5.5 mph forward on the D170)
  double hydroTau = 0.45;        // s
  // Steering column motor and linkage
  double maxSteer = 0.90;        // rad at the road wheels
  double steerRateMax = 1.35;    // rad/s at full duty, rolling
  double steerStaticFactor = 0.55; // fraction of rate available at standstill (tyre scrub)
  double steerMotorTau = 0.06;   // s
  double steerBacklash = 0.02;   // rad
  // Pedal actuator
  double pedalRateMax = 1.0;     // pedal fraction per second at full duty
  double pedalReturnTau = 0.08;  // s, spring return when the latch releases
  // Tyres / ground
  double understeer = 0.02;      // s^2/m^2 factor: r = v tan(d) / (L (1 + K v^2))
  double lateralSlipSigma = 0.015; // m/s, Gauss-Markov lateral slip
  double lateralSlipTau = 1.0;   // s
  double longSlip = 0.01;        // fraction, wheel over-speed on grass
  double tyreRadius = 0.28;      // m, nominal
  double tyreRadiusErr = 0.0;    // fraction (randomised per run)
  int toothCount = 36;           // gear-tooth target on the rear wheel hub
  double bladeSpinUp = 1.5;      // s
};

struct SensorParams {
  double gnssRate = 10, gnssLatency = 0.08;
  double fixSigma = 0.008, fixCorrSigma = 0.008, fixCorrTau = 30;   // m, m, s
  double floatSigma = 0.25, floatCorrSigma = 0.30, floatCorrTau = 20;
  double antennaBaseline = 1.0;  // m, dual-antenna heading
  double carrierSigma = 0.004;   // m per antenna (heading sigma ~ sqrt(2) * carrierSigma / baseline)
  double leverX = 0.45, leverY = 0.0;
  double gyroBiasSigma = 0.005;  // rad/s turn-on bias (1 sigma)
  double gyroBiasRw = 2e-5;      // rad/s^2/sqrt(Hz)
  double gyroArw = 0.004;        // rad/s/sqrt(Hz)
  double gyroScaleSigma = 0.005;
  double vibrationFactor = 1.5;  // noise multiplier with blades running
  double radarRate = 20, radarFov = 0.96, radarMaxRange = 10, radarMinRange = 0.2;
  double radarPd = 0.97, radarFalseRate = 0.002, radarRangeSigma = 0.05, radarBearingSigma = 0.035;
};

struct Obstacle {
  Vec2 p;
  double r = 0.3;
  Vec2 v;              // m/s (moving obstacles: people, pets)
  double t0 = 0, t1 = 1e9;  // present during [t0, t1]
  std::string kind = "static";
};

struct Canopy {
  Ring ring;
  bool dense = false;  // dense = no fix at all; otherwise float
};

struct Event {
  double t = 0;
  std::string type;    // estop, estop_release, remote_loss, remote_restore, app_hang, operator_pause, operator_resume, ack
  double value = 0;
};

struct Scenario {
  std::string name = "unnamed";
  uint64_t seed = 1;
  Region lawn;
  std::vector<Ring> noGo;
  std::vector<Obstacle> obstacles;
  std::vector<Canopy> canopies;
  std::vector<Event> events;
  Pose2 start;
  double duration = 3600;  // s, hard cap
  double slopeX = 0, slopeY = 0;  // ground gradient (rise/run) in x and y
  double fenceMargin = 1.0;       // keep-in fence = lawn grown by this (m)
  CoverageParams coverage;
  VehicleParams vehicle;
  SensorParams sensors;
  TrackerType tracker = TrackerType::PurePursuit;
  bool dualAntenna = true;
  bool deadmanRequired = false;
  bool randomise = false;  // randomise vehicle/sensor parameters from the seed (Monte Carlo)
};

struct TrajSample {
  float t, x, y, psi, ex, ey, epsi, v, steer, xte;
  uint8_t mode, blades, stateSafety;
  uint16_t pause;
  uint8_t detour;
};

struct Metrics {
  bool completed = false;
  double time = 0, distance = 0;
  double mowableArea = 0, coverage = 0, missedArea = 0, doubleCutFraction = 0, cutOutsideArea = 0;
  double xteRms = 0, xteP95 = 0, xteMax = 0;          // on straight swaths, true pose vs path
  double posErrRms = 0, posErrMax = 0, headErrRms = 0; // estimator vs truth
  double neesMean = 0;                                  // position NEES (2 dof)
  double neesFixed = 0, neesDegraded = 0;               // split by GNSS solution at the antenna
  double posErrRmsFixed = 0, posErrRmsDegraded = 0;
  double degradedTime = 0;
  int pausesObstacle = 0, pausesGnss = 0, faults = 0, safetyStops = 0;
  int collisions = 0;              // body overlapped a physical obstacle
  double maxFenceExcursion = 0;    // m the body footprint went beyond the lawn edge
  double minObstacleClearance = 1e9;
  std::vector<double> stopDistances;  // m travelled after each safety event until stopped
  std::vector<double> stopTimes;      // s
  CoverageStats plan;
  std::string endReason;
  int firstFault = 0;
  double firstFaultT = -1;
  uint16_t firstSafetyCauses = 0;
  double firstSafetyT = -1;
};

class Simulator {
 public:
  explicit Simulator(const Scenario& s);
  // Advance until done or `seconds` elapse. Returns true while still running.
  bool advance(double seconds);
  void runToEnd();
  const Metrics& metrics();
  const std::vector<TrajSample>& trajectory() const { return traj_; }
  const CoveragePlan& plan() const { return plan_; }
  const Scenario& scenario() const { return sc_; }
  // Live state for visualisation.
  Pose2 truePose() const { return {{x_, y_}, psi_}; }
  Pose2 estPose() const { return ap_.pose(); }
  double time() const { return t_; }
  double steerAngle() const { return wheelAngle_; }
  bool bladesOn() const { return bladesSpinning_; }
  const AutopilotOutput& lastOutput() const { return apOut_; }
  const fs_outputs_t& safetyOutputs() const { return fsOut_; }
  // Coverage raster (for drawing): 0 uncut, 1+ cut count; cell size and origin.
  const std::vector<uint8_t>& raster() const { return cov_; }
  int rasterW() const { return covW_; }
  int rasterH() const { return covH_; }
  double rasterCell() const { return covCell_; }
  Vec2 rasterOrigin() const { return covOrigin_; }
  void pushEvent(const Event& e) { sc_.events.push_back(e); }
  // Live interaction (browser simulator, ops app): obstacles appear from now on.
  void addObstacle(Obstacle o) {
    o.t0 = t_;
    sc_.obstacles.push_back(o);
  }
  void clearObstacles() { sc_.obstacles.clear(); }
  const Autopilot& autopilot() const { return ap_; }
  bool done() const { return done_; }
  const Region& fence() const { return fence_; }

 private:
  void physicsStep(double dt);
  void sensorsAndControl();
  void paintDeck(Vec2 a, Vec2 b);
  void finalise();
  double gauss() { return n01_(rng_); }
  bool inCanopy(Vec2 p, bool* dense) const;

  Scenario sc_;
  VehicleParams vp_;
  SensorParams sp_;
  std::mt19937_64 rng_;
  std::normal_distribution<double> n01_{0, 1};
  std::uniform_real_distribution<double> u01_{0, 1};

  CoveragePlan plan_;
  Region fence_;
  Autopilot ap_;
  AutopilotOutput apOut_;
  fs_state_t fs_;
  fs_config_t fsCfg_;
  fs_outputs_t fsOut_{};
  fs_inputs_t fsIn_{};

  // Truth
  double t_ = 0, x_ = 0, y_ = 0, psi_ = 0, v_ = 0;
  double wheelAngle_ = 0, columnAngle_ = 0, motorRate_ = 0;
  double actuatorPos_ = 0, pedalPos_ = 0;
  bool coupled_ = false, engineOn_ = true, bladesSpinning_ = false;
  double bladeOnTime_ = -1;
  double slipLat_ = 0;
  // Sensors
  double gyroBias_ = 0, gyroScale_ = 1;
  Vec2 gnssCorr_, gnssCorrFloat_;  // separate: a re-acquired fix re-resolves ambiguities
  double wheelTravel_ = 0, lastToothT_ = -1, wheelMeas_ = 0;
  long lastTooth_ = 0;
  struct PendingGnss { double tArrive; GnssSample s; };
  std::vector<PendingGnss> gnssQueue_;
  double nextGnss_ = 0, nextRadar_ = 0, nextCtl_ = 0, nextLog_ = 0, nextPaint_ = 0;
  // Operator / environment state
  bool estopPressed_ = false, remoteLost_ = false, appHung_ = false, ackPulse_ = false;
  double remoteLostAt_ = 0;  // last remote frame before the link dropped (s)
  double ackT_ = -1;
  double lastAppFrame_ = 0;
  size_t nextEvent_ = 0;
  // Bookkeeping
  std::vector<TrajSample> traj_;
  std::vector<double> swathXte_;
  double posErr2_ = 0, headErr2_ = 0, nees_ = 0;
  long estN_ = 0;
  double neesF_ = 0, neesD_ = 0, errF_ = 0, errD_ = 0;
  long nF_ = 0, nD_ = 0;
  bool lastFixed_ = true;
  Metrics m_;
  bool done_ = false;
  // Coverage raster
  std::vector<uint8_t> cov_;
  std::vector<float> covT_;
  int covW_ = 0, covH_ = 0;
  double covCell_ = 0.05;
  Vec2 covOrigin_;
  Vec2 lastDeck_;
  bool haveLastDeck_ = false;
  // Stop measurement
  struct StopWatch { double t0; double d0; bool active; };
  StopWatch stopWatch_{0, 0, false};
  uint8_t prevMode_ = 0;
  uint16_t prevPause_ = 0;
  uint8_t prevFsState_ = 0;
};

// JSON I/O
Scenario loadScenario(const std::string& path);
Scenario parseScenario(const std::string& json);
std::string metricsToJson(const Metrics& m, const Scenario& s);

}  // namespace furrow::sim
