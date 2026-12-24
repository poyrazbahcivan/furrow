#include "furrow/geodesy.hpp"

#include <cmath>

namespace furrow {
namespace {
constexpr double kA = 6378137.0;
constexpr double kF = 1.0 / 298.257223563;
constexpr double kE2 = kF * (2 - kF);
constexpr double kDeg = 3.14159265358979323846 / 180.0;
}  // namespace

void geodeticToEcef(const Geodetic& g, double& x, double& y, double& z) {
  const double lat = g.latDeg * kDeg, lon = g.lonDeg * kDeg;
  const double s = std::sin(lat), c = std::cos(lat);
  const double N = kA / std::sqrt(1 - kE2 * s * s);
  x = (N + g.h) * c * std::cos(lon);
  y = (N + g.h) * c * std::sin(lon);
  z = (N * (1 - kE2) + g.h) * s;
}

Geodetic ecefToGeodetic(double x, double y, double z) {
  // Bowring's method with iterative refinement (sub-millimetre for terrestrial heights).
  const double lon = std::atan2(y, x);
  const double p = std::hypot(x, y);
  double lat = std::atan2(z, p * (1 - kE2));
  double h = 0;
  for (int i = 0; i < 6; ++i) {
    const double s = std::sin(lat);
    const double N = kA / std::sqrt(1 - kE2 * s * s);
    h = p / std::cos(lat) - N;
    lat = std::atan2(z, p * (1 - kE2 * N / (N + h)));
  }
  return {lat / kDeg, lon / kDeg, h};
}

LocalFrame::LocalFrame(const Geodetic& o) : origin_(o) {
  geodeticToEcef(o, ox_, oy_, oz_);
  sp_ = std::sin(o.latDeg * kDeg);
  cp_ = std::cos(o.latDeg * kDeg);
  sl_ = std::sin(o.lonDeg * kDeg);
  cl_ = std::cos(o.lonDeg * kDeg);
}

void LocalFrame::toEnu(const Geodetic& g, double& e, double& n, double& u) const {
  double x, y, z;
  geodeticToEcef(g, x, y, z);
  const double dx = x - ox_, dy = y - oy_, dz = z - oz_;
  e = -sl_ * dx + cl_ * dy;
  n = -sp_ * cl_ * dx - sp_ * sl_ * dy + cp_ * dz;
  u = cp_ * cl_ * dx + cp_ * sl_ * dy + sp_ * dz;
}

Geodetic LocalFrame::fromEnu(double e, double n, double u) const {
  const double dx = -sl_ * e - sp_ * cl_ * n + cp_ * cl_ * u;
  const double dy = cl_ * e - sp_ * sl_ * n + cp_ * sl_ * u;
  const double dz = cp_ * n + sp_ * u;
  return ecefToGeodetic(ox_ + dx, oy_ + dy, oz_ + dz);
}

}  // namespace furrow
