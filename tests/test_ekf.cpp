#include "ekf_common.hpp"
TEST(circle_with_bias_and_scale) { ekfTests(); }
TEST(outlier_rejected_by_nis_gate) { ekfOutlier(); }
TEST(zero_rate_learns_bias) { ekfZupt(); }

TEST(delayed_update_equals_replay) {
  // Applying a delayed measurement must equal processing it at its true time.
  Ekf a, b;
  a.init(0, 0, 0, 0.05, 0.02, 0.0);
  b.init(0, 0, 0, 0.05, 0.02, 0.0);
  for (int k = 1; k <= 30; ++k) {
    EkfInput u{0.05, 1.2};
    a.predict(u, k * 0.01);
    if (k == 20) b.updatePosition(0.25, 0.01, 0.02, 0.20);  // b processes it on time
    b.predict(u, k * 0.01);
  }
  // b's update at k==20 was applied before predicting step 20; equivalently state at t=0.19.
  a.updatePosition(0.25, 0.01, 0.02, 0.195);
  for (int i = 0; i < 5; ++i) CHECK_NEAR(a.x()(i, 0), b.x()(i, 0), 1e-9);
  CHECK_NEAR(a.P()(0, 0), b.P()(0, 0), 1e-12);
}
RUN_TESTS()
