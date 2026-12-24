#include "furrow/path.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace furrow {

void Path::append(Vec2 p, double heading, double curvature, uint8_t flags) {
  PathPoint q;
  q.p = p;
  q.heading = heading;
  q.curvature = curvature;
  q.flags = flags;
  if (!pts.empty()) {
    const double d = norm(p - pts.back().p);
    if (d < 1e-3) {
      pts.back().flags |= flags;
      return;
    }
    q.s = pts.back().s + d;
  }
  pts.push_back(q);
}

void Path::recomputeGeometry() {
  const size_t n = pts.size();
  if (n < 2) return;
  for (size_t i = 0; i < n; ++i) {
    const Vec2 a = pts[i == 0 ? 0 : i - 1].p, b = pts[i == n - 1 ? n - 1 : i + 1].p;
    pts[i].heading = std::atan2(b.y - a.y, b.x - a.x);
  }
  for (size_t i = 1; i + 1 < n; ++i) {
    // Menger curvature of three consecutive points.
    const Vec2 a = pts[i - 1].p, b = pts[i].p, c = pts[i + 1].p;
    const double ab = norm(b - a), bc = norm(c - b), ca = norm(a - c);
    const double den = ab * bc * ca;
    pts[i].curvature = den > 1e-12 ? 2.0 * cross(b - a, c - b) / den : 0.0;
  }
  pts[0].curvature = pts[1].curvature;
  pts[n - 1].curvature = pts[n - 2].curvature;
}

void Path::computeSpeedProfile(const SpeedLimits& lim) {
  const size_t n = pts.size();
  if (n == 0) return;
  for (auto& q : pts) {
    double cap = lim.vCut;
    if (q.flags & kFlagTurn) cap = std::min(cap, lim.vTurn);
    if ((q.flags & kFlagTransit) && !(q.flags & kFlagCut)) cap = lim.vTransit;
    const double k = std::fabs(q.curvature);
    if (k > 1e-6) cap = std::min(cap, std::sqrt(lim.aLat / k));
    q.speed = cap;
  }
  pts[0].speed = 0;
  pts[n - 1].speed = 0;
  // Forward pass (acceleration), then backward pass (deceleration): v^2 = v0^2 + 2 a ds.
  for (size_t i = 1; i < n; ++i) {
    const double ds = pts[i].s - pts[i - 1].s;
    pts[i].speed = std::min(pts[i].speed, std::sqrt(pts[i - 1].speed * pts[i - 1].speed + 2 * lim.accel * ds));
  }
  for (size_t i = n - 1; i-- > 0;) {
    const double ds = pts[i + 1].s - pts[i].s;
    pts[i].speed = std::min(pts[i].speed, std::sqrt(pts[i + 1].speed * pts[i + 1].speed + 2 * lim.decel * ds));
  }
}

static Projection projectSeg(const Path& path, size_t i, Vec2 p) {
  const PathPoint& a = path.pts[i];
  const PathPoint& b = path.pts[i + 1];
  const Vec2 ab = b.p - a.p;
  const double L2 = dot(ab, ab);
  double t = L2 > 0 ? dot(p - a.p, ab) / L2 : 0;
  t = std::clamp(t, 0.0, 1.0);
  Projection pr;
  pr.idx = i;
  pr.point = a.p + ab * t;
  pr.s = a.s + (b.s - a.s) * t;
  pr.heading = std::atan2(ab.y, ab.x);
  pr.curvature = a.curvature + (b.curvature - a.curvature) * t;
  pr.lateral = cross(ab, p - a.p) / std::sqrt(std::max(L2, 1e-12));
  return pr;
}

Projection Path::project(Vec2 p, size_t hint, double window) const {
  Projection best;
  if (pts.size() < 2) {
    if (!pts.empty()) best.point = pts[0].p;
    return best;
  }
  hint = std::min(hint, pts.size() - 2);
  const double s0 = pts[hint].s;
  size_t lo = hint, hi = hint;
  while (lo > 0 && s0 - pts[lo].s < window) --lo;
  while (hi + 2 < pts.size() && pts[hi].s - s0 < window) ++hi;
  double bestD = std::numeric_limits<double>::infinity();
  for (size_t i = lo; i <= hi; ++i) {
    Projection pr = projectSeg(*this, i, p);
    const double d = norm(p - pr.point);
    if (d < bestD - 1e-9) {
      bestD = d;
      best = pr;
    }
  }
  return best;
}

Projection Path::projectGlobal(Vec2 p) const {
  Projection best;
  double bestD = std::numeric_limits<double>::infinity();
  for (size_t i = 0; i + 1 < pts.size(); ++i) {
    Projection pr = projectSeg(*this, i, p);
    const double d = norm(p - pr.point);
    if (d < bestD) {
      bestD = d;
      best = pr;
    }
  }
  return best;
}

size_t Path::indexAt(double s, size_t hint) const {
  if (pts.size() < 2) return 0;
  size_t i = std::min(hint, pts.size() - 2);
  while (i > 0 && pts[i].s > s) --i;
  while (i + 2 < pts.size() && pts[i + 1].s < s) ++i;
  return i;
}

PathPoint Path::at(double s, size_t* hint) const {
  if (pts.empty()) return {};
  if (pts.size() == 1 || s <= 0) return pts.front();
  if (s >= length()) return pts.back();
  const size_t i = indexAt(s, hint ? *hint : 0);
  if (hint) *hint = i;
  const PathPoint& a = pts[i];
  const PathPoint& b = pts[i + 1];
  const double t = (b.s - a.s) > 0 ? (s - a.s) / (b.s - a.s) : 0;
  PathPoint q = a;
  q.p = a.p + (b.p - a.p) * t;
  q.s = s;
  q.heading = a.heading + wrapAngle(b.heading - a.heading) * t;
  q.curvature = a.curvature + (b.curvature - a.curvature) * t;
  q.speed = a.speed + (b.speed - a.speed) * t;
  return q;
}

}  // namespace furrow
