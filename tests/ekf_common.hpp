// Shared EKF scenarios for the double and float builds.
#pragma once
#include "check.hpp"
#include "furrow/ekf.hpp"
#include <random>
using namespace furrow;

// Ground truth: drive a circle of radius R at speed v; gyro has bias, wheel has scale error.
struct Truth { double x, y, psi; };
inline Truth circleTruth(double t, double R, double v) {
  const double w = v / R;
  return {R * std::sin(w * t), R * (1 - std::cos(w * t)), w * t};
}

inline void runCircle(double& maxErr, double& biasErr, double& scaleErr, double& meanNees, bool delayed) {
  EkfParams p;
  p.leverX = real(0.45);
  Ekf f(p);
  const double R = 8, v = 1.5, bias = 0.006, scale = 1.025;
  std::mt19937 rng(42);
  std::normal_distribution<double> N(0, 1);
  f.init(real(0), real(0), real(0), real(0.02), real(0.02), 0.0);
  maxErr = 0;
  double neesSum = 0;
  int neesN = 0;
  const double dt = 0.01;
  for (int k = 1; k <= 6000; ++k) {
    const double t = k * dt;
    const double w = v / R;
    EkfInput u;
    u.gyroZ = real(w + bias + 0.003 * N(rng));
    u.wheelSpeed = real(v / scale);  // odometer under-reads: true scale factor = 1.025
    f.predict(u, t);
    if (k % 10 == 0) {
      const double tm = delayed ? t - 0.08 : t;
      Truth tr = circleTruth(tm, R, v);
      const double ax = tr.x + std::cos(tr.psi) * 0.45 + 0.01 * N(rng);
      const double ay = tr.y + std::sin(tr.psi) * 0.45 + 0.01 * N(rng);
      f.updatePosition(real(ax), real(ay), real(0.01), tm);
    }
    if (t > 20) {
      Truth tr = circleTruth(t, R, v);
      const double ex = f.x()(0, 0) - tr.x, ey = f.x()(1, 0) - tr.y;
      maxErr = std::max(maxErr, std::hypot(ex, ey));
      // Position NEES (2 dof).
      const double a = f.P()(0, 0), b = f.P()(0, 1), c = f.P()(1, 1);
      const double det = a * c - b * b;
      neesSum += (c * ex * ex - 2 * b * ex * ey + a * ey * ey) / det;
      ++neesN;
    }
  }
  biasErr = std::fabs(f.x()(4, 0) - bias);
  scaleErr = std::fabs(f.x()(3, 0) - scale);
  meanNees = neesSum / neesN;
}

inline void ekfTests() {
  double maxErr, biasErr, scaleErr, nees;
  runCircle(maxErr, biasErr, scaleErr, nees, false);
  std::printf("  circle: max err %.4f m, bias err %.5f rad/s, scale err %.4f, mean NEES %.2f (2 dof)\n", maxErr, biasErr, scaleErr, nees);
  CHECK(maxErr < 0.05);
  CHECK(biasErr < 0.002);
  CHECK(scaleErr < 0.01);
  CHECK(nees < 6.0);  // consistent or conservative (ideal 2)
  runCircle(maxErr, biasErr, scaleErr, nees, true);
  std::printf("  circle, 80 ms GNSS latency: max err %.4f m, mean NEES %.2f\n", maxErr, nees);
  CHECK(maxErr < 0.05);
  CHECK(nees < 6.0);
}

inline void ekfOutlier() {
  Ekf f;
  f.init(real(0), real(0), real(0), real(0.02), real(0.01), 0.0);
  for (int k = 1; k <= 100; ++k) f.predict({real(0), real(1.0)}, k * 0.01);
  auto r = f.updatePosition(real(6.0), real(5.0), real(0.02), 1.0);  // 5 m jump: multipath
  CHECK(!r.accepted);
  CHECK(r.nis > 100);
  CHECK(std::fabs(f.x()(1, 0)) < 0.1);
}

inline void ekfZupt() {
  EkfParams p;
  Ekf f(p);
  f.init(real(0), real(0), real(0), real(0.02), real(0.01), 0.0);
  for (int k = 1; k <= 50; ++k) {
    f.predict({real(0.01), real(0)}, k * 0.1);
    f.updateZeroRate(real(0.01), real(0.0005));
  }
  CHECK_NEAR(f.x()(4, 0), 0.01, 5e-4);
}
