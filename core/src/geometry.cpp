#include "furrow/geometry.hpp"

#include <algorithm>
#include <limits>

#include "clipper2/clipper.h"

namespace furrow {

double signedArea(const Ring& r) {
  double a = 0;
  const size_t n = r.size();
  for (size_t i = 0; i < n; ++i) a += cross(r[i], r[(i + 1) % n]);
  return 0.5 * a;
}

double regionArea(const Region& r) {
  double a = std::fabs(signedArea(r.outer));
  for (const auto& h : r.holes) a -= std::fabs(signedArea(h));
  return a;
}

bool pointInRing(const Ring& r, Vec2 p) {
  bool in = false;
  const size_t n = r.size();
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const Vec2 a = r[i], b = r[j];
    if ((a.y > p.y) != (b.y > p.y)) {
      const double xi = a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y);
      if (p.x < xi) in = !in;
    }
  }
  return in;
}

bool pointInRegion(const Region& r, Vec2 p) {
  if (!pointInRing(r.outer, p)) return false;
  for (const auto& h : r.holes)
    if (pointInRing(h, p)) return false;
  return true;
}

double segmentDistance(Vec2 a, Vec2 b, Vec2 p, Vec2* closest) {
  const Vec2 ab = b - a;
  const double L2 = dot(ab, ab);
  double t = L2 > 0 ? dot(p - a, ab) / L2 : 0;
  t = std::clamp(t, 0.0, 1.0);
  const Vec2 c = a + ab * t;
  if (closest) *closest = c;
  return norm(p - c);
}

static int orient(Vec2 a, Vec2 b, Vec2 c) {
  const double v = cross(b - a, c - a);
  return (v > 1e-12) - (v < -1e-12);
}

bool segmentsIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
  const int o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
  if (o1 != o2 && o3 != o4) return true;
  auto onSeg = [](Vec2 p, Vec2 q, Vec2 r) {
    return std::min(p.x, r.x) - 1e-12 <= q.x && q.x <= std::max(p.x, r.x) + 1e-12 &&
           std::min(p.y, r.y) - 1e-12 <= q.y && q.y <= std::max(p.y, r.y) + 1e-12;
  };
  if (o1 == 0 && onSeg(a, c, b)) return true;
  if (o2 == 0 && onSeg(a, d, b)) return true;
  if (o3 == 0 && onSeg(c, a, d)) return true;
  if (o4 == 0 && onSeg(c, b, d)) return true;
  return false;
}

static void ringClosest(const Ring& r, Vec2 p, double& best, Vec2& bestPt, Vec2& bestDir) {
  const size_t n = r.size();
  for (size_t i = 0; i < n; ++i) {
    Vec2 c;
    const double d = segmentDistance(r[i], r[(i + 1) % n], p, &c);
    if (d < best) {
      best = d;
      bestPt = c;
      bestDir = r[(i + 1) % n] - r[i];
    }
  }
}

BoundaryDistance signedDistance(const Region& r, Vec2 p) {
  double best = std::numeric_limits<double>::infinity();
  Vec2 pt, dir;
  ringClosest(r.outer, p, best, pt, dir);
  for (const auto& h : r.holes) ringClosest(h, p, best, pt, dir);
  BoundaryDistance out;
  const bool inside = pointInRegion(r, p);
  out.d = inside ? best : -best;
  out.closest = pt;
  const Vec2 v = p - pt;
  const double nv = norm(v);
  if (nv > 1e-9) {
    out.normal = inside ? (v * -1.0) / nv : v / nv;  // outward
  } else {
    // On the boundary: outward normal is the right-hand perpendicular of a CCW edge.
    const double nd = norm(dir);
    out.normal = nd > 0 ? Vec2{dir.y / nd, -dir.x / nd} : Vec2{1, 0};
  }
  return out;
}

void normalise(Region& r) {
  if (signedArea(r.outer) < 0) std::reverse(r.outer.begin(), r.outer.end());
  for (auto& h : r.holes)
    if (signedArea(h) > 0) std::reverse(h.begin(), h.end());
}

// ---- Clipper2 bridge -------------------------------------------------------
namespace {
using namespace Clipper2Lib;
constexpr int kPrec = 4;  // 0.1 mm

PathD toPath(const Ring& r) {
  PathD p;
  p.reserve(r.size());
  for (auto v : r) p.emplace_back(v.x, v.y);
  return p;
}
Ring toRing(const PathD& p) {
  Ring r;
  r.reserve(p.size());
  for (auto& v : p) r.push_back({v.x, v.y});
  return r;
}
PathsD toPaths(const std::vector<Region>& in) {
  PathsD out;
  for (auto reg : in) {
    normalise(reg);
    out.push_back(toPath(reg.outer));
    for (auto& h : reg.holes) out.push_back(toPath(h));
  }
  return out;
}
void collect(const PolyPathD& node, std::vector<Region>& out) {
  for (size_t i = 0; i < node.Count(); ++i) {
    const PolyPathD* outer = node.Child(i);
    Region reg;
    reg.outer = toRing(outer->Polygon());
    for (size_t j = 0; j < outer->Count(); ++j) {
      const PolyPathD* hole = outer->Child(j);
      reg.holes.push_back(toRing(hole->Polygon()));
      collect(*hole, out);  // islands inside holes
    }
    normalise(reg);
    if (reg.outer.size() >= 3) out.push_back(std::move(reg));
  }
}
std::vector<Region> fromPaths(const PathsD& paths) {
  PolyTreeD tree;
  BooleanOp(ClipType::Union, FillRule::NonZero, paths, PathsD{}, tree, kPrec);
  std::vector<Region> out;
  collect(tree, out);
  return out;
}
}  // namespace

std::vector<Region> offsetRegions(const std::vector<Region>& in, double delta, double arcTol) {
  PathsD paths = toPaths(in);
  PathsD res = InflatePaths(paths, delta, JoinType::Round, EndType::Polygon, 2.0, kPrec, arcTol);
  return fromPaths(res);
}

std::vector<Region> subtractRings(const std::vector<Region>& subject, const std::vector<Ring>& clip) {
  PathsD s = toPaths(subject);
  PathsD c;
  for (auto r : clip) {
    if (signedArea(r) < 0) std::reverse(r.begin(), r.end());
    c.push_back(toPath(r));
  }
  PolyTreeD tree;
  BooleanOp(ClipType::Difference, FillRule::NonZero, s, c, tree, kPrec);
  std::vector<Region> out;
  collect(tree, out);
  return out;
}

std::vector<Region> roundCorners(const std::vector<Region>& in, double r) {
  if (r <= 0) return in;
  // Opening (erode then dilate) rounds convex corners; closing rounds concave ones.
  auto opened = offsetRegions(offsetRegions(in, -r), r);
  return offsetRegions(offsetRegions(opened, r), -r);
}

static void dp(const Ring& r, size_t i0, size_t i1, double tol, std::vector<char>& keep) {
  double best = -1;
  size_t idx = i0;
  for (size_t i = i0 + 1; i < i1; ++i) {
    const double d = segmentDistance(r[i0], r[i1], r[i]);
    if (d > best) { best = d; idx = i; }
  }
  if (best > tol) {
    keep[idx] = 1;
    dp(r, i0, idx, tol, keep);
    dp(r, idx, i1, tol, keep);
  }
}

Ring simplifyRing(const Ring& in, double tol) {
  if (in.size() < 4) return in;
  // Split at the vertex farthest from vertex 0 so the closed ring becomes two open chains.
  size_t far = 0;
  double fd = -1;
  for (size_t i = 1; i < in.size(); ++i) {
    const double d = norm(in[i] - in[0]);
    if (d > fd) { fd = d; far = i; }
  }
  Ring ext = in;
  ext.push_back(in[0]);
  std::vector<char> keep(ext.size(), 0);
  keep[0] = keep[far] = keep[ext.size() - 1] = 1;
  dp(ext, 0, far, tol, keep);
  dp(ext, far, ext.size() - 1, tol, keep);
  Ring out;
  for (size_t i = 0; i + 1 < ext.size(); ++i)
    if (keep[i]) out.push_back(ext[i]);
  return out;
}

}  // namespace furrow
