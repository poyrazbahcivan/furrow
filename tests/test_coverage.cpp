#include "check.hpp"
#include "furrow/coverage.hpp"
#include <algorithm>
#include <cstdio>
using namespace furrow;

static Ring circle(Vec2 c, double r, int n = 24) {
  Ring out;
  for (int i = 0; i < n; ++i) out.push_back(c + unit(2 * kPi * i / n) * r);
  return out;
}

// Fraction of the mowable area covered by the deck swept along cut segments (raster, 5 cm).
static double coverage(const CoveragePlan& plan, double tool) {
  double xmin = 1e9, ymin = 1e9, xmax = -1e9, ymax = -1e9;
  for (const auto& r : plan.mowable)
    for (auto v : r.outer) { xmin = std::min(xmin, v.x); xmax = std::max(xmax, v.x); ymin = std::min(ymin, v.y); ymax = std::max(ymax, v.y); }
  const double c = 0.05;
  const int nx = int((xmax - xmin) / c) + 1, ny = int((ymax - ymin) / c) + 1;
  std::vector<char> cut(size_t(nx) * ny, 0);
  const auto& P = plan.path.pts;
  for (size_t i = 1; i < P.size(); ++i) {
    if (!(P[i].flags & kFlagCut)) continue;
    const Vec2 a = P[i - 1].p, b = P[i].p;
    const double h = tool / 2;
    int x0 = std::max(0, int((std::min(a.x, b.x) - h - xmin) / c)), x1 = std::min(nx - 1, int((std::max(a.x, b.x) + h - xmin) / c));
    int y0 = std::max(0, int((std::min(a.y, b.y) - h - ymin) / c)), y1 = std::min(ny - 1, int((std::max(a.y, b.y) + h - ymin) / c));
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x)
        if (segmentDistance(a, b, {xmin + (x + 0.5) * c, ymin + (y + 0.5) * c}) <= h) cut[size_t(y) * nx + x] = 1;
  }
  long in = 0, done = 0;
  for (int y = 0; y < ny; ++y)
    for (int x = 0; x < nx; ++x) {
      Vec2 p{xmin + (x + 0.5) * c, ymin + (y + 0.5) * c};
      bool inside = false;
      for (const auto& r : plan.mowable) inside |= pointInRegion(r, p);
      if (!inside) continue;
      ++in;
      done += cut[size_t(y) * nx + x];
    }
  return double(done) / double(in);
}

TEST(rectangle_lawn_full_coverage) {
  Region lawn{{{0, 0}, {30, 0}, {30, 20}, {0, 20}}, {}};
  CoverageParams p;
  auto plan = planCoverage(lawn, {}, p, {{1, 1}, 0});
  CHECK(plan.error.empty());
  CHECK(plan.stats.swaths > 10);
  CHECK(plan.stats.transitFallbacks == 0);
  CHECK(plan.stats.headlandPasses == requiredHeadlandPasses(p) || plan.stats.headlandPasses == p.headlandPasses);
  // Sweep should run along the long side (fewest turns): angle ~ 0 or pi.
  const double a = std::fmod(plan.stats.sweepAngle + kPi, kPi);
  CHECK(a < 0.05 || a > kPi - 0.05);
  const double cov = coverage(plan, p.toolWidth);
  std::printf("  rectangle: %d swaths, %d headland, %.1f m, coverage %.4f\n", plan.stats.swaths, plan.stats.headlandPasses, plan.stats.pathLength, cov);
  CHECK(cov > 0.985);
}

TEST(path_stays_inside_with_clearance_and_bounded_curvature) {
  Region lawn{{{0, 0}, {25, 0}, {32, 12}, {18, 24}, {2, 18}}, {}};
  CoverageParams p;
  auto plan = planCoverage(lawn, {circle({14, 10}, 1.2)}, p, {{3, 3}, 0});
  CHECK(plan.error.empty());
  const double w = p.toolWidth - p.overlap;
  int outside = 0, inTree = 0, tooSharp = 0;
  for (size_t i = 3; i < plan.path.size(); ++i) {
    const auto& q = plan.path.pts[i];
    if (signedDistance(lawn, q.p).d < w / 2 - 0.08) ++outside;
    if (norm(q.p - Vec2{14, 10}) < 1.2 + p.noGoMargin - 0.02) ++inTree;
    if ((q.flags & kFlagTurn) && std::fabs(q.curvature) > 1.0 / p.minTurnRadius + 1e-6) ++tooSharp;
  }
  std::printf("  pentagon+tree: %d swaths, %d cells, %d fallbacks, outside=%d inTree=%d sharp=%d\n", plan.stats.swaths, plan.stats.cells, plan.stats.transitFallbacks, outside, inTree, tooSharp);
  CHECK(outside == 0);
  CHECK(inTree == 0);
  CHECK(tooSharp == 0);
  const double cov = coverage(plan, p.toolWidth);
  std::printf("  pentagon+tree coverage %.4f\n", cov);
  CHECK(cov > 0.97);
}

TEST(speed_profile_respects_lateral_accel) {
  Region lawn{{{0, 0}, {20, 0}, {20, 15}, {0, 15}}, {}};
  CoverageParams p;
  auto plan = planCoverage(lawn, {}, p, {{1, 1}, 0});
  for (const auto& q : plan.path.pts) CHECK(q.speed * q.speed * std::fabs(q.curvature) <= p.speeds.aLat + 1e-6);
}

TEST(rejects_degenerate_input) {
  auto plan = planCoverage(Region{{{0, 0}, {0.5, 0}, {0, 0.5}}, {}}, {}, CoverageParams{}, {});
  CHECK(!plan.error.empty());
}
RUN_TESTS()
