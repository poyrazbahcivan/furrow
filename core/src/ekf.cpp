#include "furrow/ekf.hpp"

#include <cmath>

namespace furrow {
namespace {
constexpr real kPiR = real(3.14159265358979323846);
real wrapR(real a) {
  while (a > kPiR) a -= 2 * kPiR;
  while (a <= -kPiR) a += 2 * kPiR;
  return a;
}
}  // namespace

void Ekf::init(real px, real py, real psi, real sigPos, real sigPsi, double t) {
  x_ = Vec<N>();
  x_(0, 0) = px;
  x_(1, 0) = py;
  x_(2, 0) = wrapR(psi);
  x_(3, 0) = 1;
  x_(4, 0) = 0;
  Pm_ = Mat<N, N>();
  Pm_(0, 0) = Pm_(1, 1) = sigPos * sigPos;
  Pm_(2, 2) = sigPsi * sigPsi;
  Pm_(3, 3) = real(0.03 * 0.03);  // 3 % tyre radius uncertainty
  Pm_(4, 4) = real(0.01 * 0.01);  // 0.6 deg/s initial bias uncertainty
  solution_ = 3;
  corrSigma_ = P_.corrSigmaFixed;
  corrTau_ = P_.corrTauFixed;
  Pm_(5, 5) = Pm_(6, 6) = corrSigma_ * corrSigma_;
  t_ = t;
  init_ = true;
  rejects_ = 0;
  count_ = 0;
  head_ = 0;
  hist_[head_] = {t, x_, Pm_, {}, 0};
  head_ = (head_ + 1) % kHistory;
  count_ = 1;
}

void Ekf::propagate(Vec<N>& x, Mat<N, N>& P, const EkfInput& u, real dt) const {
  if (dt <= 0) return;
  const real ks = x(3, 0), bg = x(4, 0);
  const real v = ks * u.wheelSpeed;
  const real w = u.gyroZ - bg;
  const real psiM = x(2, 0) + w * dt * real(0.5);  // midpoint heading (second-order accurate)
  const real c = std::cos(psiM), s = std::sin(psiM);

  x(0, 0) += v * c * dt;
  x(1, 0) += v * s * dt;
  x(2, 0) = wrapR(x(2, 0) + w * dt);

  Mat<N, N> F = Mat<N, N>::identity();
  F(0, 2) = -v * s * dt;
  F(0, 3) = u.wheelSpeed * c * dt;
  F(0, 4) = v * s * dt * dt * real(0.5);
  F(1, 2) = v * c * dt;
  F(1, 3) = u.wheelSpeed * s * dt;
  F(1, 4) = -v * c * dt * dt * real(0.5);
  F(2, 4) = -dt;
  const real phi = std::exp(-dt / corrTau_);
  F(5, 5) = F(6, 6) = phi;
  x(5, 0) *= phi;
  x(6, 0) *= phi;

  // Process noise from continuous-time densities.
  const real av = std::fabs(v);
  const real sAlong = P_.odoNoiseRel * av + P_.odoNoiseAbs;
  const real sLat = P_.lateralSlip * av;
  // Densities in m/s/sqrt(Hz): position random walk variance grows as sigma^2 * dt.
  const real qA = sAlong * sAlong * dt;
  const real qL = sLat * sLat * dt;
  Mat<N, N> Q;
  // Along/lateral position noise rotated into the world frame.
  Q(0, 0) = c * c * qA + s * s * qL;
  Q(1, 1) = s * s * qA + c * c * qL;
  Q(0, 1) = Q(1, 0) = c * s * (qA - qL);
  Q(2, 2) = P_.gyroArw * P_.gyroArw * dt;
  Q(3, 3) = P_.scaleRw * P_.scaleRw * dt;
  Q(4, 4) = P_.gyroBiasRw * P_.gyroBiasRw * dt;
  Q(5, 5) = Q(6, 6) = corrSigma_ * corrSigma_ * (1 - phi * phi);

  P = F * P * F.t() + Q;
  P.symmetrise();
}

void Ekf::predict(const EkfInput& u, double t) {
  if (!init_) return;
  const real dt = static_cast<real>(t - t_);
  if (dt <= 0) return;
  propagate(x_, Pm_, u, dt);
  t_ = t;
  lastSpeed_ = x_(3, 0) * u.wheelSpeed;
  lastRate_ = u.gyroZ - x_(4, 0);
  hist_[head_] = {t, x_, Pm_, u, dt};
  head_ = (head_ + 1) % kHistory;
  if (count_ < kHistory) ++count_;
}

int Ekf::findHistory(double tm) const {
  // Walk backwards from the newest entry.
  for (int i = 0; i < count_; ++i) {
    const int k = (head_ - 1 - i + 2 * kHistory) % kHistory;
    if (hist_[k].t <= tm + 1e-9) return k;
  }
  return -1;
}

void Ekf::repropagateFrom(int k) {
  Vec<N> x = hist_[k].x;
  Mat<N, N> P = hist_[k].P;
  int j = (k + 1) % kHistory;
  while (j != head_) {
    propagate(x, P, hist_[j].u, hist_[j].dt);
    hist_[j].x = x;
    hist_[j].P = P;
    j = (j + 1) % kHistory;
  }
  x_ = x;
  Pm_ = P;
}

template <size_t M>
EkfUpdateResult Ekf::applyUpdate(const Mat<M, 1>& innov, const Mat<M, N>& H, const Mat<M, M>& R, real gate) {
  EkfUpdateResult res;
  Mat<M, M> S = H * Pm_ * H.t() + R;
  Mat<M, M> Si;
  if (!invertSpd(S, Si)) return res;
  const real nis = (innov.t() * Si * innov)(0, 0);
  res.nis = nis;
  for (size_t i = 0; i < M && i < 2; ++i) res.innovation[i] = innov(i, 0);
  if (nis > gate) return res;
  const Mat<N, M> K = Pm_ * H.t() * Si;
  x_ = x_ + K * innov;
  x_(2, 0) = wrapR(x_(2, 0));
  // Joseph form keeps P symmetric positive definite in single precision.
  const Mat<N, N> IKH = Mat<N, N>::identity() - K * H;
  Pm_ = IKH * Pm_ * IKH.t() + K * R * K.t();
  Pm_.symmetrise();
  res.accepted = true;
  return res;
}

void Ekf::setSolution(int sol) {
  if (sol == solution_) return;
  solution_ = sol;
  corrSigma_ = sol >= 3 ? P_.corrSigmaFixed : sol == 2 ? P_.corrSigmaFloat : P_.corrSigmaSingle;
  corrTau_ = sol >= 3 ? P_.corrTauFixed : sol == 2 ? P_.corrTauFloat : P_.corrTauSingle;
  // A change of solution type is a discontinuity in the correlated error: restart its state.
  x_(5, 0) = x_(6, 0) = 0;
  for (int i = 0; i < N; ++i) {
    Pm_(5, i) = Pm_(i, 5) = 0;
    Pm_(6, i) = Pm_(i, 6) = 0;
  }
  Pm_(5, 5) = Pm_(6, 6) = corrSigma_ * corrSigma_;
}

EkfUpdateResult Ekf::updatePosition(real ex, real ey, real sigma, double tm, int solution) {
  EkfUpdateResult res;
  if (!init_) return res;
  const int k = findHistory(tm);
  const Vec<N> xNow = x_;
  const Mat<N, N> PNow = Pm_;
  if (k >= 0) {
    x_ = hist_[k].x;
    Pm_ = hist_[k].P;
  }
  // A solution-type switch is applied at the measurement time, then re-propagated.
  setSolution(solution);
  // White part of the receiver's reported sigma.
  const real wMin = solution >= 3 ? P_.whiteMinFixed : solution == 2 ? P_.whiteMinFloat : P_.whiteMinSingle;
  const real sw2 = sigma * sigma - corrSigma_ * corrSigma_;
  const real sigmaW = std::sqrt(sw2 > wMin * wMin ? sw2 : wMin * wMin);
  const real psi = x_(2, 0);
  const real c = std::cos(psi), s = std::sin(psi);
  const real lx = P_.leverX, ly = P_.leverY;
  Mat<2, 1> innov;
  innov(0, 0) = ex - (x_(0, 0) + c * lx - s * ly + x_(5, 0));
  innov(1, 0) = ey - (x_(1, 0) + s * lx + c * ly + x_(6, 0));
  Mat<2, N> H;
  H(0, 0) = 1;
  H(1, 1) = 1;
  H(0, 2) = -s * lx - c * ly;
  H(1, 2) = c * lx - s * ly;
  H(0, 5) = 1;
  H(1, 6) = 1;
  Mat<2, 2> R;
  R(0, 0) = R(1, 1) = sigmaW * sigmaW;
  res = applyUpdate(innov, H, R, P_.gateChi2Pos);
  if (res.accepted) {
    rejects_ = 0;
  } else if (++rejects_ > P_.maxConsecutiveRejects) {
    // The filter has diverged (or the vehicle was moved while off): trust GNSS again.
    x_(0, 0) = ex - (c * lx - s * ly);
    x_(1, 0) = ey - (s * lx + c * ly);
    Pm_(0, 0) = Pm_(1, 1) = sigma * sigma * 4;
    Pm_(0, 1) = Pm_(1, 0) = 0;
    for (int i = 2; i < N; ++i) Pm_(0, i) = Pm_(i, 0) = Pm_(1, i) = Pm_(i, 1) = 0;
    x_(5, 0) = x_(6, 0) = 0;
    rejects_ = 0;
    res.reinitialised = true;
  }
  if (k >= 0) {
    hist_[k].x = x_;
    hist_[k].P = Pm_;
    repropagateFrom(k);
  } else if (!res.accepted && !res.reinitialised) {
    x_ = xNow;
    Pm_ = PNow;
  }
  return res;
}

EkfUpdateResult Ekf::updateHeading(real psi, real sigma, double tm) {
  EkfUpdateResult res;
  if (!init_) return res;
  const int k = findHistory(tm);
  if (k >= 0) {
    x_ = hist_[k].x;
    Pm_ = hist_[k].P;
  }
  Mat<1, 1> innov;
  innov(0, 0) = wrapR(psi - x_(2, 0));
  Mat<1, N> H;
  H(0, 2) = 1;
  Mat<1, 1> R;
  R(0, 0) = sigma * sigma;
  res = applyUpdate(innov, H, R, P_.gateChi2Heading);
  if (k >= 0) {
    hist_[k].x = x_;
    hist_[k].P = Pm_;
    repropagateFrom(k);
  }
  return res;
}

EkfUpdateResult Ekf::updateZeroRate(real gyroMean, real sigma) {
  EkfUpdateResult res;
  if (!init_) return res;
  Mat<1, 1> innov;
  innov(0, 0) = gyroMean - x_(4, 0);
  Mat<1, N> H;
  H(0, 4) = 1;
  Mat<1, 1> R;
  R(0, 0) = sigma * sigma;
  res = applyUpdate(innov, H, R, real(1e9));
  // Store the corrected state as the newest history entry so later delayed updates keep it.
  const int k = (head_ - 1 + kHistory) % kHistory;
  hist_[k].x = x_;
  hist_[k].P = Pm_;
  return res;
}

}  // namespace furrow
