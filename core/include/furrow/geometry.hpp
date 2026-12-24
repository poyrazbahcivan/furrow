// Furrow core: planar geometry in a local East-North frame (metres, radians).
// Portable C++17, no allocation in the hot paths used by firmware (signedDistance, pointIn*).
#pragma once
#include <cmath>
#include <vector>

namespace furrow {

constexpr double kPi = 3.14159265358979323846;

struct Vec2 {
  double x = 0, y = 0;
  constexpr Vec2() = default;
  constexpr Vec2(double x_, double y_) : x(x_), y(y_) {}
  constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  constexpr Vec2 operator*(double k) const { return {x * k, y * k}; }
  constexpr Vec2 operator/(double k) const { return {x / k, y / k}; }
  Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
  Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
};

inline double dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline double cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline double norm(Vec2 a) { return std::hypot(a.x, a.y); }
inline Vec2 unit(double heading) { return {std::cos(heading), std::sin(heading)}; }
inline Vec2 rotate(Vec2 a, double t) {
  const double c = std::cos(t), s = std::sin(t);
  return {c * a.x - s * a.y, s * a.x + c * a.y};
}
inline Vec2 perpLeft(Vec2 a) { return {-a.y, a.x}; }

// Wrap to (-pi, pi].
inline double wrapAngle(double a) {
  a = std::fmod(a + kPi, 2.0 * kPi);
  if (a <= 0) a += 2.0 * kPi;
  return a - kPi;
}

struct Pose2 {
  Vec2 p;
  double heading = 0;
};

using Ring = std::vector<Vec2>;  // closed implicitly (last != first)

struct Region {
  Ring outer;               // counter-clockwise
  std::vector<Ring> holes;  // clockwise
};

double signedArea(const Ring& r);  // > 0 for counter-clockwise
double regionArea(const Region& r);
bool pointInRing(const Ring& r, Vec2 p);
bool pointInRegion(const Region& r, Vec2 p);

struct BoundaryDistance {
  double d = 0;    // signed: > 0 inside the region, < 0 outside
  Vec2 normal;     // unit vector pointing out of the region at the closest boundary point
  Vec2 closest;    // closest boundary point
};
BoundaryDistance signedDistance(const Region& r, Vec2 p);

// Distance from p to segment ab, with the closest point.
double segmentDistance(Vec2 a, Vec2 b, Vec2 p, Vec2* closest = nullptr);
bool segmentsIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d);

// Polygon operations (Clipper2). delta < 0 shrinks. Round joins, arc tolerance in metres.
std::vector<Region> offsetRegions(const std::vector<Region>& in, double delta, double arcTol = 0.01);
std::vector<Region> subtractRings(const std::vector<Region>& subject, const std::vector<Ring>& clip);
// Morphological smoothing so the boundary of the result has radius >= r at every corner.
std::vector<Region> roundCorners(const std::vector<Region>& in, double r);
// Orientation-normalise: outer CCW, holes CW.
void normalise(Region& r);
// Remove points closer than tol along the ring and collinear points (Douglas-Peucker).
Ring simplifyRing(const Ring& r, double tol);

}  // namespace furrow
