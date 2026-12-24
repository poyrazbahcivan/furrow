#include "furrow/geofence.hpp"

#include <algorithm>
#include <cmath>

namespace furrow {

double normalCdf(double z) { return 0.5 * std::erfc(-z / std::sqrt(2.0)); }

GeofenceStatus assessGeofence(const Region& fence, Vec2 p, double cxx, double cxy, double cyy,
                              const GeofenceParams& gp) {
  GeofenceStatus st;
  const BoundaryDistance bd = signedDistance(fence, p);
  const Vec2 n = bd.normal;
  const double var = n.x * n.x * cxx + 2 * n.x * n.y * cxy + n.y * n.y * cyy;
  st.distance = bd.d;
  st.sigmaN = std::sqrt(std::max(var, 1e-8));
  st.pOutside = normalCdf(-bd.d / st.sigmaN);
  st.breach = st.pOutside > gp.pStop;
  // Usable distance before the boundary, after the uncertainty margin.
  const double usable = bd.d - gp.kSigma * st.sigmaN - gp.minMargin;
  if (usable <= 0 || st.breach) {
    st.speedLimit = 0;
  } else {
    // Solve v*t_r + v^2/(2a) = usable for v.
    const double a = gp.brakeDecel, tr = gp.reactionTime;
    st.speedLimit = -a * tr + std::sqrt(a * a * tr * tr + 2 * a * usable);
  }
  return st;
}

}  // namespace furrow
