#include "check.hpp"
#include "furrow/geometry.hpp"
#include "furrow/geodesy.hpp"
#include "furrow/geofence.hpp"
using namespace furrow;

static Region square(double s) { return Region{{{0, 0}, {s, 0}, {s, s}, {0, s}}, {}}; }

TEST(area_and_containment) {
  Region r = square(10);
  r.holes.push_back({{4, 4}, {4, 6}, {6, 6}, {6, 4}});
  CHECK_NEAR(regionArea(r), 96, 1e-9);
  CHECK(pointInRegion(r, {1, 1}));
  CHECK(!pointInRegion(r, {5, 5}));
  CHECK(!pointInRegion(r, {11, 5}));
}

TEST(signed_distance_and_normal) {
  Region r = square(10);
  auto d = signedDistance(r, {1, 5});
  CHECK_NEAR(d.d, 1, 1e-9);
  CHECK_NEAR(d.normal.x, -1, 1e-9);
  auto o = signedDistance(r, {12, 5});
  CHECK_NEAR(o.d, -2, 1e-9);
  CHECK_NEAR(o.normal.x, 1, 1e-9);
}

TEST(offset_square_inset) {
  auto in = offsetRegions({square(10)}, -1.0);
  CHECK(in.size() == 1);
  CHECK_NEAR(regionArea(in[0]), 64, 0.05);
  auto out = offsetRegions({square(10)}, 1.0);
  // 10x10 grown by 1 with round corners: 100 + 4*10 + pi
  CHECK_NEAR(regionArea(out[0]), 140 + kPi, 0.1);
}

TEST(subtract_hole) {
  auto res = subtractRings({square(10)}, {{{4, 4}, {6, 4}, {6, 6}, {4, 6}}});
  CHECK(res.size() == 1);
  CHECK(res[0].holes.size() == 1);
  CHECK_NEAR(regionArea(res[0]), 96, 1e-3);
}

TEST(round_corners_limits_radius) {
  auto r = roundCorners({square(10)}, 2.0);
  // A square opened by r loses (4 - pi) r^2.
  CHECK_NEAR(regionArea(r[0]), 100 - (4 - kPi) * 4, 0.2);  // polygonal arcs (0.01 m tolerance)
}

TEST(geodesy_roundtrip) {
  LocalFrame f({47.0, 8.0, 280.0});  // arbitrary datum
  double e, n, u;
  const Geodetic g{47.0001, 8.0006, 281.0};
  f.toEnu(g, e, n, u);
  CHECK_NEAR(n, 11.1, 0.05);   // 0.0001 deg lat ~ 11.1 m
  CHECK_NEAR(e, 45.6, 0.2);    // 0.0006 deg lon * cos(47) ~ 45.6 m
  Geodetic b = f.fromEnu(e, n, u);
  CHECK_NEAR(b.latDeg, g.latDeg, 1e-9);
  CHECK_NEAR(b.lonDeg, g.lonDeg, 1e-9);
  CHECK_NEAR(b.h, g.h, 1e-4);
}

TEST(geofence_probability) {
  Region r = square(10);
  // 0.3 m inside the left edge with sigma 0.1 m -> P(out) = Phi(-3) ~ 1.35e-3
  auto st = assessGeofence(r, {0.3, 5}, 0.01, 0, 0.01);
  CHECK_NEAR(st.pOutside, 1.35e-3, 1e-4);
  CHECK(st.breach);
  auto far = assessGeofence(r, {5, 5}, 0.0001, 0, 0.0001);
  CHECK(!far.breach);
  CHECK(far.speedLimit > 2.0);
  auto close = assessGeofence(r, {0.5, 5}, 0.0001, 0, 0.0001);
  CHECK(close.speedLimit < far.speedLimit);
  CHECK(close.speedLimit > 0);
}
RUN_TESTS()
