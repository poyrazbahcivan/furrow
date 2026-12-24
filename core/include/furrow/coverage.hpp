// Coverage path planner for a front-steered riding mower (cannot pivot in place).
//
// Pipeline: mowable area = lawn minus inflated no-go zones -> headland rings (perimeter passes,
// corner radius >= turning radius) -> interior swaths at the sweep angle that minimises
// turns -> boustrophedon cells -> cell order -> curvature-bounded Dubins turns checked for
// clearance -> visibility-graph transit as a fallback -> speed profile.
#pragma once
#include <string>
#include <vector>

#include "furrow/geometry.hpp"
#include "furrow/path.hpp"

namespace furrow {

struct CoverageParams {
  double toolWidth = 1.07;      // m, deck cut width (D170 42" deck)
  double overlap = 0.10;        // m, overlap between neighbouring passes
  double minTurnRadius = 1.20;  // m at the rear axle; D170 geometric minimum is 1.22/tan(0.90) = 0.97 m, +25 % margin for steering-rate limits
  int headlandPasses = 2;       // minimum; raised automatically if turns need more room
  double sweepAngle = -1;       // rad; < 0 selects automatically
  double noGoMargin = 0.35;     // m, inflation of no-go zones (half body overhang + margin)
  double step = 0.20;           // m, path sampling
  double turnCostMetres = 6.0;  // cost of one turn, used when choosing the sweep angle
  double frontOverhang = 1.45;  // m, front bumper ahead of the rear-axle reference
  double maxOverhang = 0.6;     // m the bumper may pass the lawn edge during turns (< fence margin)
  SpeedLimits speeds;
};

struct CoverageStats {
  double mowableArea = 0;     // m^2
  double sweepAngle = 0;      // rad
  int headlandPasses = 0;
  int swaths = 0;
  int cells = 0;
  int turns = 0;
  int transitFallbacks = 0;   // transitions that needed the visibility-graph route
  double pathLength = 0;      // m
  double cutLength = 0;       // m with blades engaged
  double estimatedTime = 0;   // s at the reference speeds
};

struct CoveragePlan {
  Path path;
  CoverageStats stats;
  std::vector<Region> mowable;   // lawn minus inflated no-go zones
  std::vector<Region> interior;  // area covered by straight swaths
  std::string error;             // empty on success
};

CoveragePlan planCoverage(const Region& lawn, const std::vector<Ring>& noGo, const CoverageParams& params,
                          Pose2 start);

// Smallest headland width (multiple of the pass spacing) that contains an adjacent-swath turn.
int requiredHeadlandPasses(const CoverageParams& p);

}  // namespace furrow
