// A sampled reference path with arc length, curvature, speed and cut flags.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "furrow/geometry.hpp"

namespace furrow {

enum PathFlag : uint8_t {
  kFlagCut = 1,       // blades engaged on this point
  kFlagTurn = 2,      // headland turn between swaths
  kFlagHeadland = 4,  // perimeter pass
  kFlagTransit = 8,   // connecting move (blades may be off)
  kFlagSwath = 16,    // straight interior swath
};

struct PathPoint {
  Vec2 p;
  double heading = 0;
  double curvature = 0;  // 1/m, + left
  double s = 0;          // arc length from path start
  double speed = 0;      // reference speed, m/s
  uint8_t flags = 0;
};

struct Projection {
  size_t idx = 0;      // segment [idx, idx+1]
  double s = 0;        // arc length of the projected point
  Vec2 point;
  double heading = 0;
  double curvature = 0;
  double lateral = 0;  // signed cross-track error, + when the query point is left of the path
};

struct SpeedLimits {
  double vCut = 1.6;      // m/s on straight cutting passes
  double vTurn = 0.8;     // m/s cap on turns
  double vTransit = 1.8;  // m/s cap on transit
  double aLat = 0.6;      // m/s^2 lateral comfort/traction limit
  double accel = 0.4;     // m/s^2
  double decel = 0.6;     // m/s^2
};

class Path {
 public:
  std::vector<PathPoint> pts;

  bool empty() const { return pts.empty(); }
  size_t size() const { return pts.size(); }
  double length() const { return pts.empty() ? 0 : pts.back().s; }

  // Append a point; arc length is accumulated. Duplicate points (< 1 mm) are skipped.
  void append(Vec2 p, double heading, double curvature, uint8_t flags);
  // Recompute headings and curvatures from geometry where `onlyMissing` is false.
  void recomputeGeometry();
  // Assign speeds from curvature and flags, then enforce accel/decel limits.
  void computeSpeedProfile(const SpeedLimits& lim);
  // Closest point search near `hint` (segment index), within +/- window metres of arc length.
  Projection project(Vec2 p, size_t hint, double window = 6.0) const;
  Projection projectGlobal(Vec2 p) const;
  // Interpolated point at arc length s.
  PathPoint at(double s, size_t* hint = nullptr) const;
  size_t indexAt(double s, size_t hint = 0) const;
};

}  // namespace furrow
