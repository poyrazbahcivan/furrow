// Probabilistic geofence: uses the estimator covariance, not just the point estimate.
//
// For the position estimate p with covariance P, the distance to the boundary along the outward
// normal n is approximately Gaussian with standard deviation sigma_n = sqrt(n' P n). Then
//   P(outside) = Phi(-d / sigma_n)
// where d is the signed distance (positive inside). The machine stops when P(outside) exceeds
// pStop, and its allowed speed falls linearly to zero as the 3-sigma margin is consumed, so that
// it can always brake before the boundary: v_max = sqrt(2 * a_brake * max(0, d - k*sigma_n - d0)).
#pragma once
#include "furrow/geometry.hpp"

namespace furrow {

struct GeofenceParams {
  double pStop = 1e-3;       // stop when P(outside) exceeds this
  double kSigma = 3.0;       // margin in standard deviations
  double brakeDecel = 1.2;   // m/s^2, measured hydrostatic braking (design target)
  double reactionTime = 0.25;// s, sensing to pedal release
  double minMargin = 0.10;   // m
};

struct GeofenceStatus {
  double distance = 0;   // signed, m
  double sigmaN = 0;     // m
  double pOutside = 0;
  double speedLimit = 0; // m/s
  bool breach = false;
};

double normalCdf(double z);

// cov = 2x2 position covariance {xx, xy, yy}.
GeofenceStatus assessGeofence(const Region& fence, Vec2 p, double covXX, double covXY, double covYY,
                              const GeofenceParams& gp = GeofenceParams());

}  // namespace furrow
