// Same scenarios compiled with FURROW_REAL_FLOAT (the ESP32-S3 configuration).
#include "ekf_common.hpp"
TEST(f32_circle_with_bias_and_scale) { static_assert(sizeof(furrow::real) == 4, "float build"); ekfTests(); }
TEST(f32_outlier_rejected) { ekfOutlier(); }
TEST(f32_zero_rate_learns_bias) { ekfZupt(); }
RUN_TESTS()
