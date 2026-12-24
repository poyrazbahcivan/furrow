#include "tilt.h"

uint32_t ft_isqrt64(uint64_t v) {
  uint64_t r = 0, bit = (uint64_t)1 << 62;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) {
      v -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return (uint32_t)r;
}

/* atan(t) for t = num/den in [0,1], millidegrees. Rational approximation
 * atan(t) ~ t (pi/4 + 0.273 (1 - t)) radians (max error 0.0038 rad = 0.22 deg) is too coarse, so use
 * the 3rd-order form atan(t) ~ (pi/4) t - t (t - 1)(0.2447 + 0.0663 t), max error 0.0015 rad. */
static int32_t atan01_mdeg(int64_t num, int64_t den) {
  if (den == 0) return 45000;
  /* t in Q16 */
  const int64_t t = (num << 16) / den;
  const int64_t one = 1 << 16;
  /* radians in Q16: (pi/4) t - t (t - 1)(0.2447 + 0.0663 t) */
  const int64_t c1 = 51472;               /* pi/4 in Q16 */
  const int64_t a = 16037, bq = 4345;     /* 0.2447, 0.0663 in Q16 */
  const int64_t poly = a + ((bq * t) >> 16);
  const int64_t r = ((c1 * t) >> 16) - (((t * (t - one)) >> 16) * poly >> 16);
  /* radians Q16 -> millidegrees: * 180000 / pi / 65536 */
  return (int32_t)((r * 57296) >> 16) ; /* 180000/pi = 57295.78 */
}

int32_t ft_atan2_mdeg(int32_t y, int32_t x) {
  int64_t ay = y < 0 ? -(int64_t)y : y;
  int64_t ax = x < 0 ? -(int64_t)x : x;
  int32_t a;
  if (ay <= ax) a = atan01_mdeg(ay, ax);
  else a = 90000 - atan01_mdeg(ax, ay);
  if (x < 0) a = 180000 - a;
  return a;
}

int32_t ft_tilt_mdeg(int32_t ax, int32_t ay, int32_t az) {
  const uint32_t h = ft_isqrt64((uint64_t)((int64_t)ax * ax + (int64_t)ay * ay));
  return ft_atan2_mdeg((int32_t)h, az);
}
