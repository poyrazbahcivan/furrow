/* Integer tilt from a 3-axis accelerometer (no FPU, no libm): angle between the measured gravity
 * vector and the sensor z axis, in millidegrees. Max error < 0.2 deg (tests/test_safety_app.cpp). */
#ifndef FURROW_TILT_H
#define FURROW_TILT_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
uint32_t ft_isqrt64(uint64_t v);
/* atan2(y, x) for y >= 0, x any sign, result in millidegrees [0, 180000]. */
int32_t ft_atan2_mdeg(int32_t y, int32_t x);
int32_t ft_tilt_mdeg(int32_t ax, int32_t ay, int32_t az);
#ifdef __cplusplus
}
#endif
#endif
