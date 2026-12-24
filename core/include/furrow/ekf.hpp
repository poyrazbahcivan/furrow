// Planar navigation EKF for a rear-wheel-driven, front-steered mower.
//
// State x = [px, py, psi, ks, bg]
//   px, py  rear-axle centre in the local East-North frame (m)
//   psi     heading, counter-clockwise from East (rad)
//   ks      wheel-odometer scale factor (tyre radius error, ~1)
//   bg      z-gyro bias (rad/s)
// Inputs (propagation): z-gyro rate, rear-wheel speed.
// Measurements: RTK antenna position (with lever arm), dual-antenna heading, stationary gyro (ZUPT).
// Delayed GNSS measurements are applied at their timestamp and the filter is re-propagated
// to the present from a ring buffer of inputs ("latency compensation").
#pragma once
#include <cstdint>

#include "furrow/mat.hpp"

namespace furrow {

struct EkfParams {
  real gyroArw = real(0.0035);       // rad/s/sqrt(Hz)  (~0.2 deg/sqrt(h)... conservative for MEMS + vibration)
  real gyroBiasRw = real(2e-5);      // rad/s^2/sqrt(Hz)
  real odoNoiseRel = real(0.04);     // fraction of speed, 1/sqrt(Hz)
  real odoNoiseAbs = real(0.01);     // m/s/sqrt(Hz)
  real lateralSlip = real(0.03);     // fraction of speed, 1/sqrt(Hz)
  real scaleRw = real(1e-4);         // 1/s/sqrt(Hz)
  real leverX = real(0.45);          // antenna position in body frame, forward of rear axle (m)
  real leverY = real(0.0);           // left (m)
  real gateChi2Pos = real(13.8);     // 2 dof, p = 0.999
  real gateChi2Heading = real(10.8); // 1 dof, p = 0.999
  int maxConsecutiveRejects = 15;    // then reinitialise position from GNSS
};

struct EkfInput {
  real gyroZ = 0;       // rad/s
  real wheelSpeed = 0;  // m/s
};

struct EkfUpdateResult {
  bool accepted = false;
  real nis = 0;          // normalised innovation squared
  real innovation[2] = {0, 0};
  bool reinitialised = false;
};

class Ekf {
 public:
  static constexpr int N = 5;
  static constexpr int kHistory = 96;  // >= max GNSS latency * propagation rate (0.96 s at 100 Hz)

  explicit Ekf(const EkfParams& p = EkfParams()) : P_(p) {}

  void init(real px, real py, real psi, real sigPos, real sigPsi, double t);
  bool initialised() const { return init_; }

  // Propagate to time t (seconds, monotonic) with inputs held over [t_prev, t].
  void predict(const EkfInput& u, double t);

  // Measurements stamped at time tm <= now.
  EkfUpdateResult updatePosition(real ex, real ey, real sigma, double tm);
  EkfUpdateResult updateHeading(real psi, real sigma, double tm);
  // Stationary: the measured gyro rate is a direct measurement of the bias.
  EkfUpdateResult updateZeroRate(real gyroMean, real sigma);

  const Vec<N>& x() const { return x_; }
  const Mat<N, N>& P() const { return Pm_; }
  double time() const { return t_; }
  real speed() const { return lastSpeed_; }
  real yawRate() const { return lastRate_; }

 private:
  struct Entry {
    double t;
    Vec<N> x;
    Mat<N, N> P;
    EkfInput u;
    real dt;
  };

  void propagate(Vec<N>& x, Mat<N, N>& P, const EkfInput& u, real dt) const;
  template <size_t M>
  EkfUpdateResult applyUpdate(const Mat<M, 1>& innov, const Mat<M, N>& H, const Mat<M, M>& R, real gate);
  int findHistory(double tm) const;  // index (in ring order) of the last entry with t <= tm, or -1
  void repropagateFrom(int k);

  EkfParams P_;
  Vec<N> x_;
  Mat<N, N> Pm_;
  double t_ = 0;
  bool init_ = false;
  int rejects_ = 0;
  real lastSpeed_ = 0, lastRate_ = 0;

  Entry hist_[kHistory];
  int head_ = 0;   // next write slot
  int count_ = 0;
};

}  // namespace furrow
