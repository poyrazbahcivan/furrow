// Dubins shortest paths (forward-only, bounded curvature) between two poses.
// Reference: Shkel & Lumelsky, "Classification of the Dubins set", Robotics and Autonomous Systems, 2001.
#pragma once
#include <array>
#include <vector>

#include "furrow/geometry.hpp"

namespace furrow {

enum class DubinsWord { LSL = 0, LSR, RSL, RSR, RLR, LRL };

struct DubinsPath {
  Pose2 start;
  double rho = 1;                 // turning radius
  DubinsWord word = DubinsWord::LSL;
  std::array<double, 3> seg{};    // normalised segment lengths (angle for arcs, length/rho for straight)
  double length() const { return (seg[0] + seg[1] + seg[2]) * rho; }
  Pose2 sample(double s) const;   // pose at arc length s in [0, length()]
  // Sampled poses every `step` metres; the curvature of each sample is written to `curv` if given.
  std::vector<Pose2> sampleAll(double step, std::vector<double>* curv = nullptr) const;
};

// All feasible words, sorted by length (shortest first).
std::vector<DubinsPath> dubinsAll(const Pose2& a, const Pose2& b, double rho);
// Shortest word; returns false if none (cannot happen for valid inputs).
bool dubinsShortest(const Pose2& a, const Pose2& b, double rho, DubinsPath* out);

}  // namespace furrow
