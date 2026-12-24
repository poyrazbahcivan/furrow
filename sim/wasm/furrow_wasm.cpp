// WebAssembly binding: the real furrow core + simulator behind a small C ABI for the browser.
// The page loads a scenario (same JSON as the CLI), steps it in real time or faster, reads the
// live state into a Float64Array, draws the planned path and coverage raster, and injects events
// (e-stop, remote loss, obstacles) exactly as the regression scenarios do.
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "furrow/geometry.hpp"
#include "furrow/mission.hpp"
#include "furrow_sim/sim.hpp"

using namespace furrow;
using namespace furrow::sim;

namespace {
std::unique_ptr<Simulator> g_sim;
std::vector<float> g_path;      // x, y, flags per point
std::vector<uint8_t> g_mask;    // 1 where a raster cell is mowable
long g_maskCells = 0;
std::string g_text;             // last string returned to JS
std::vector<uint8_t> g_mission; // last encoded mission (FRWM v1)
double g_state[32];
}  // namespace

extern "C" {

// Memory for strings passed in from JS.
__attribute__((export_name("furrow_alloc"))) void* furrow_alloc(size_t n) { return std::malloc(n); }
__attribute__((export_name("furrow_free"))) void furrow_free(void* p) { std::free(p); }

// Returns 0 on success, 1 if the planner could not plan the lawn (error text via furrow_text).
__attribute__((export_name("furrow_create"))) int furrow_create(const char* json) {
  Scenario sc = parseScenario(json);
  g_sim = std::make_unique<Simulator>(sc);
  const CoveragePlan& plan = g_sim->plan();
  g_text = plan.error;
  g_path.clear();
  for (size_t i = 0; i < plan.path.size(); ++i) {
    const PathPoint& p = plan.path.pts[i];
    g_path.push_back(float(p.p.x));
    g_path.push_back(float(p.p.y));
    g_path.push_back(float(p.flags));
  }
  const int w = g_sim->rasterW(), h = g_sim->rasterH();
  const double cell = g_sim->rasterCell();
  const Vec2 o = g_sim->rasterOrigin();
  g_mask.assign(size_t(w) * size_t(h), 0);
  g_maskCells = 0;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const Vec2 c{o.x + (x + 0.5) * cell, o.y + (y + 0.5) * cell};
      bool m = false;
      for (const auto& r : plan.mowable) m |= pointInRegion(r, c);
      g_mask[size_t(y) * w + x] = m;
      g_maskCells += m;
    }
  return plan.error.empty() ? 0 : 1;
}

// Advance simulated time. Returns 1 while the run continues.
__attribute__((export_name("furrow_advance"))) int furrow_advance(double seconds) {
  return g_sim && g_sim->advance(seconds) ? 1 : 0;
}

// Live state. Layout (indices) is mirrored in site/ops JS: see STATE_FIELDS there.
__attribute__((export_name("furrow_state"))) const double* furrow_state() {
  std::memset(g_state, 0, sizeof g_state);
  if (!g_sim) return g_state;
  const Pose2 tp = g_sim->truePose(), ep = g_sim->estPose();
  const AutopilotOutput& o = g_sim->lastOutput();
  const fs_outputs_t& fs = g_sim->safetyOutputs();
  long cut = 0;
  const auto& r = g_sim->raster();
  for (size_t i = 0; i < r.size(); ++i) cut += (r[i] > 0) && g_mask[i];
  double* s = g_state;
  s[0] = g_sim->time();
  s[1] = tp.p.x; s[2] = tp.p.y; s[3] = tp.heading;
  s[4] = ep.p.x; s[5] = ep.p.y; s[6] = ep.heading;
  s[7] = o.speedCmd; s[8] = g_sim->steerAngle();
  s[9] = double(o.mode); s[10] = o.pause; s[11] = o.fault;
  s[12] = fs.state; s[13] = fs.causes;
  s[14] = g_sim->bladesOn(); s[15] = o.xte;
  s[16] = g_maskCells ? double(cut) / double(g_maskCells) : 0;
  s[17] = g_sim->autopilot().positionSigma();
  s[18] = o.fenceDistance; s[19] = o.progress;
  s[20] = g_sim->done();
  s[21] = fs.drive_a && fs.drive_b; s[22] = fs.pto; s[23] = fs.pedal_hold;
  s[24] = g_sim->plan().stats.mowableArea; s[25] = g_sim->plan().stats.pathLength;
  s[26] = g_sim->plan().stats.estimatedTime; s[27] = o.fencePOut;
  s[28] = g_sim->plan().stats.sweepAngle;
  return g_state;
}

__attribute__((export_name("furrow_path"))) const float* furrow_path() { return g_path.data(); }
__attribute__((export_name("furrow_path_count"))) int furrow_path_count() { return int(g_path.size() / 3); }

__attribute__((export_name("furrow_raster"))) const uint8_t* furrow_raster() { return g_sim->raster().data(); }
__attribute__((export_name("furrow_raster_w"))) int furrow_raster_w() { return g_sim->rasterW(); }
__attribute__((export_name("furrow_raster_h"))) int furrow_raster_h() { return g_sim->rasterH(); }
__attribute__((export_name("furrow_raster_cell"))) double furrow_raster_cell() { return g_sim->rasterCell(); }
__attribute__((export_name("furrow_raster_ox"))) double furrow_raster_ox() { return g_sim->rasterOrigin().x; }
__attribute__((export_name("furrow_raster_oy"))) double furrow_raster_oy() { return g_sim->rasterOrigin().y; }
__attribute__((export_name("furrow_mask"))) const uint8_t* furrow_mask() { return g_mask.data(); }

// Events by code: 0 estop, 1 estop_release, 2 remote_loss, 3 remote_restore, 4 app_hang,
// 5 operator_pause, 6 operator_resume, 7 ack. They take effect at the current time.
__attribute__((export_name("furrow_event"))) void furrow_event(int code) {
  static const char* names[] = {"estop", "estop_release", "remote_loss", "remote_restore",
                                "app_hang", "operator_pause", "operator_resume", "ack"};
  if (!g_sim || code < 0 || code > 7) return;
  g_sim->pushEvent({g_sim->time(), names[code], 0});
}

__attribute__((export_name("furrow_add_obstacle"))) void furrow_add_obstacle(double x, double y, double r, double vx, double vy) {
  if (!g_sim) return;
  Obstacle o;
  o.p = {x, y};
  o.r = r;
  o.v = {vx, vy};
  o.kind = (vx != 0 || vy != 0) ? "moving" : "static";
  g_sim->addObstacle(o);
}

__attribute__((export_name("furrow_clear_obstacles"))) void furrow_clear_obstacles() {
  if (g_sim) g_sim->clearObstacles();
}

__attribute__((export_name("furrow_metrics_json"))) const char* furrow_metrics_json() {
  g_text = g_sim ? metricsToJson(g_sim->metrics(), g_sim->scenario()) : "{}";
  return g_text.c_str();
}

// Encode the current plan and keep-in fence as an FRWM v1 mission (the format the kit's /mission
// endpoint accepts), anchored at the surveyed origin. Returns the byte count; 0 on failure.
__attribute__((export_name("furrow_mission"))) int furrow_mission(double latDeg, double lonDeg, double h) {
  if (!g_sim || !g_sim->plan().error.empty()) return 0;
  Mission m;
  m.origin = {latDeg, lonDeg, h};
  m.path = g_sim->plan().path;
  m.fence = g_sim->fence();
  g_mission = encodeMission(m);
  Mission check;
  if (!decodeMission(g_mission.data(), g_mission.size(), check, &g_text)) return 0;
  return int(g_mission.size());
}
__attribute__((export_name("furrow_mission_ptr"))) const uint8_t* furrow_mission_ptr() { return g_mission.data(); }

__attribute__((export_name("furrow_text"))) const char* furrow_text() { return g_text.c_str(); }
}
