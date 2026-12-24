#include <fstream>
#include <sstream>
#include <stdexcept>

#include "furrow_sim/sim.hpp"
#include "nlohmann/json.hpp"

namespace furrow::sim {
using nlohmann::json;

static Vec2 v2(const json& j) { return {j.at(0).get<double>(), j.at(1).get<double>()}; }
static Ring ring(const json& j) {
  Ring r;
  for (const auto& p : j) r.push_back(v2(p));
  return r;
}

Scenario parseScenario(const std::string& text) {
  const json j = json::parse(text);
  Scenario s;
  s.name = j.value("name", "unnamed");
  s.seed = j.value("seed", uint64_t(1));
  s.duration = j.value("duration", 3600.0);
  s.lawn.outer = ring(j.at("lawn").at("outer"));
  if (j.at("lawn").contains("holes"))
    for (const auto& h : j.at("lawn").at("holes")) s.lawn.holes.push_back(ring(h));
  if (j.contains("noGo"))
    for (const auto& r : j.at("noGo")) s.noGo.push_back(ring(r));
  if (j.contains("obstacles"))
    for (const auto& o : j.at("obstacles")) {
      Obstacle ob;
      ob.p = v2(o.at("p"));
      ob.r = o.value("r", 0.3);
      if (o.contains("v")) ob.v = v2(o.at("v"));
      ob.t0 = o.value("t0", 0.0);
      ob.t1 = o.value("t1", 1e9);
      ob.kind = o.value("kind", "static");
      s.obstacles.push_back(ob);
    }
  if (j.contains("canopies"))
    for (const auto& c : j.at("canopies")) s.canopies.push_back({ring(c.at("ring")), c.value("dense", false)});
  if (j.contains("events"))
    for (const auto& e : j.at("events")) s.events.push_back({e.at("t").get<double>(), e.at("type").get<std::string>(), e.value("value", 0.0)});
  if (j.contains("start")) {
    s.start.p = v2(j.at("start").at("p"));
    s.start.heading = j.at("start").value("heading", 0.0);
  }
  if (j.contains("slope")) {
    s.slopeX = j.at("slope").at(0).get<double>();
    s.slopeY = j.at("slope").at(1).get<double>();
  }
  const std::string tr = j.value("tracker", "pure_pursuit");
  s.tracker = tr == "stanley" ? TrackerType::Stanley : TrackerType::PurePursuit;
  s.dualAntenna = j.value("dualAntenna", true);
  s.deadmanRequired = j.value("deadmanRequired", false);
  s.randomise = j.value("randomise", false);
  s.fenceMargin = j.value("fenceMargin", 1.0);
  if (j.contains("coverage")) {
    const auto& c = j.at("coverage");
    s.coverage.toolWidth = c.value("toolWidth", s.coverage.toolWidth);
    s.coverage.overlap = c.value("overlap", s.coverage.overlap);
    s.coverage.minTurnRadius = c.value("minTurnRadius", s.coverage.minTurnRadius);
    s.coverage.headlandPasses = c.value("headlandPasses", s.coverage.headlandPasses);
    s.coverage.sweepAngle = c.value("sweepAngle", s.coverage.sweepAngle);
    s.coverage.noGoMargin = c.value("noGoMargin", s.coverage.noGoMargin);
  }
  return s;
}

#ifndef FURROW_NO_FILES
Scenario loadScenario(const std::string& path) {
  std::ifstream f(path);
  if (!f) throw std::runtime_error("cannot open " + path);
  std::stringstream ss;
  ss << f.rdbuf();
  return parseScenario(ss.str());
}
#endif

std::string metricsToJson(const Metrics& m, const Scenario& s) {
  json j;
  j["scenario"] = s.name;
  j["seed"] = s.seed;
  j["completed"] = m.completed;
  j["endReason"] = m.endReason;
  j["time_s"] = m.time;
  j["distance_m"] = m.distance;
  j["mowableArea_m2"] = m.mowableArea;
  j["coverage"] = m.coverage;
  j["missedArea_m2"] = m.missedArea;
  j["doubleCutFraction"] = m.doubleCutFraction;
  j["cutOutsideArea_m2"] = m.cutOutsideArea;
  j["xte"] = {{"rms_m", m.xteRms}, {"p95_m", m.xteP95}, {"max_m", m.xteMax}};
  j["estimator"] = {{"posErrRms_m", m.posErrRms}, {"posErrMax_m", m.posErrMax}, {"headErrRms_rad", m.headErrRms}, {"neesMean", m.neesMean}, {"neesFixed", m.neesFixed}, {"neesDegraded", m.neesDegraded}, {"posErrRmsFixed_m", m.posErrRmsFixed}, {"posErrRmsDegraded_m", m.posErrRmsDegraded}, {"degradedTime_s", m.degradedTime}};
  j["events"] = {{"pausesObstacle", m.pausesObstacle}, {"pausesGnss", m.pausesGnss}, {"faults", m.faults}, {"safetyStops", m.safetyStops}, {"collisionSamples", m.collisions}};
  j["firstFault"] = {{"code", m.firstFault}, {"t", m.firstFaultT}};
  j["firstSafetyStop"] = {{"causes", m.firstSafetyCauses}, {"t", m.firstSafetyT}};
  j["maxFenceExcursion_m"] = m.maxFenceExcursion;
  j["minObstacleClearance_m"] = m.minObstacleClearance > 1e8 ? json(nullptr) : json(m.minObstacleClearance);
  j["stopDistances_m"] = m.stopDistances;
  j["stopTimes_s"] = m.stopTimes;
  j["plan"] = {{"mowableArea_m2", m.plan.mowableArea}, {"sweepAngle_rad", m.plan.sweepAngle}, {"headlandPasses", m.plan.headlandPasses},
               {"swaths", m.plan.swaths}, {"cells", m.plan.cells}, {"turns", m.plan.turns}, {"transitFallbacks", m.plan.transitFallbacks},
               {"pathLength_m", m.plan.pathLength}, {"estimatedTime_s", m.plan.estimatedTime}};
  return j.dump(2);
}

}  // namespace furrow::sim
