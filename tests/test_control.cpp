#include "check.hpp"
#include "furrow/control.hpp"
#include <cstdio>
using namespace furrow;

TEST(pid_antiwindup_limits_overshoot) {
  // Plant: integrator with saturating actuator (steering column), y' = 1.2 * u.
  PidGains g{6.0, 2.0, 0.08, 0.01, -1, 1, 0, 0};
  Pid pid(g);
  double y = 0, peak = 0;
  for (int k = 0; k < 400; ++k) {
    const double u = pid.update(0.6, y, 0.01);
    y += 1.2 * u * 0.01;
    peak = std::max(peak, y);
  }
  std::printf("  steer step 0.6 rad: final %.4f, overshoot %.1f%%\n", y, 100 * (peak - 0.6) / 0.6);
  CHECK_NEAR(y, 0.6, 0.01);
  CHECK(peak < 0.6 * 1.10);
}

static double runTracker(TrackerType type, double y0, double v, double* maxXte) {
  // Kinematic bicycle (rear axle reference) following the x-axis from a lateral offset.
  VehicleGeometry g;
  TrackerParams p;
  p.type = type;
  PathTracker tr(g, p);
  Path path;
  for (int i = 0; i <= 400; ++i) path.append({i * 0.1, 0}, 0, 0, kFlagCut);
  SpeedLimits lim;
  lim.vCut = v;
  path.computeSpeedProfile(lim);
  tr.setPath(&path);
  Pose2 x{{0, y0}, 0};
  double delta = 0;
  *maxXte = 0;
  double last = 0;
  for (int k = 0; k < 3000; ++k) {
    auto o = tr.update(x, v);
    if (o.done) break;
    // Steering rate limit of the column motor.
    const double dmax = g.maxSteerRate * 0.01;
    delta += std::clamp(o.steer - delta, -dmax, dmax);
    x.p += unit(x.heading) * (v * 0.01);
    x.heading += v / g.wheelbase * std::tan(delta) * 0.01;
    if (x.p.x > 10) *maxXte = std::max(*maxXte, std::fabs(x.p.y));
    last = x.p.y;
  }
  return last;
}

TEST(pure_pursuit_converges) {
  double m;
  const double e = runTracker(TrackerType::PurePursuit, 1.0, 1.5, &m);
  std::printf("  pure pursuit: residual %.4f m, max |xte| after 10 m %.4f m\n", e, m);
  CHECK(std::fabs(e) < 0.02);
  CHECK(m < 0.05);
}

TEST(stanley_converges) {
  double m;
  const double e = runTracker(TrackerType::Stanley, 1.0, 1.5, &m);
  std::printf("  stanley: residual %.4f m, max |xte| after 10 m %.4f m\n", e, m);
  CHECK(std::fabs(e) < 0.02);
  CHECK(m < 0.05);
}

TEST(speed_controller_tracks_with_deadband) {
  // Hydro: v' = (gain * dead(pedal) - v)/tau
  SpeedController sc;
  double v = 0, pedal = 0;
  for (int k = 0; k < 1500; ++k) {
    pedal = sc.update(1.5, v, 0.01);
    const double eff = std::fabs(pedal) < 0.08 ? 0 : (pedal - std::copysign(0.08, pedal));
    const double vss = eff / 0.33;  // slightly different from the controller's model on purpose
    v += (vss - v) / 0.5 * 0.01;
  }
  CHECK_NEAR(v, 1.5, 0.03);
}
RUN_TESTS()
