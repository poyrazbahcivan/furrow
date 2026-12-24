#include "check.hpp"
#include "furrow/dubins.hpp"
#include <random>
using namespace furrow;

TEST(endpoint_reached_all_words) {
  std::mt19937 rng(7);
  std::uniform_real_distribution<double> U(-10, 10), A(-kPi, kPi);
  int n = 0;
  for (int k = 0; k < 500; ++k) {
    Pose2 a{{U(rng), U(rng)}, A(rng)}, b{{U(rng), U(rng)}, A(rng)};
    for (const auto& d : dubinsAll(a, b, 1.3)) {
      Pose2 e = d.sample(d.length());
      CHECK_NEAR(e.p.x, b.p.x, 1e-6);
      CHECK_NEAR(e.p.y, b.p.y, 1e-6);
      CHECK_NEAR(wrapAngle(e.heading - b.heading), 0, 1e-6);
      ++n;
    }
  }
  CHECK(n > 1500);
}

TEST(straight_line_is_shortest) {
  DubinsPath d;
  CHECK(dubinsShortest({{0, 0}, 0}, {{10, 0}, 0}, 1.0, &d));
  CHECK_NEAR(d.length(), 10, 1e-9);
}

TEST(u_turn_wide_spacing) {
  // Spacing 2R: a semicircle, length pi R.
  DubinsPath d;
  dubinsShortest({{0, 0}, 0}, {{0, 2}, kPi}, 1.0, &d);
  CHECK_NEAR(d.length(), kPi, 1e-6);
}

TEST(curvature_bounded) {
  DubinsPath d;
  dubinsShortest({{0, 0}, 0}, {{0, 0.9}, kPi}, 0.95, &d);
  std::vector<double> k;
  auto s = d.sampleAll(0.05, &k);
  for (size_t i = 1; i + 1 < s.size(); ++i) {
    // Discrete heading change per step must not exceed step / R (+ tolerance at segment joints).
    const double dh = std::fabs(wrapAngle(s[i + 1].heading - s[i].heading));
    const double ds = d.length() / (s.size() - 1);
    CHECK(dh <= ds / 0.95 + 1e-6);
  }
}
RUN_TESTS()
