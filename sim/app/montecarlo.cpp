// furrow-montecarlo: N randomised runs of a scenario in parallel; JSON-lines per run + summary.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "furrow_sim/sim.hpp"

using namespace furrow::sim;

struct Stat {
  std::vector<double> v;
  void add(double x) { v.push_back(x); }
  std::string summary() const {
    if (v.empty()) return "{}";
    std::vector<double> s = v;
    std::sort(s.begin(), s.end());
    double mean = 0;
    for (double x : s) mean += x;
    mean /= double(s.size());
    double var = 0;
    for (double x : s) var += (x - mean) * (x - mean);
    const double sd = s.size() > 1 ? std::sqrt(var / double(s.size() - 1)) : 0;
    const double ci = 1.96 * sd / std::sqrt(double(s.size()));
    char buf[320];
    std::snprintf(buf, sizeof buf,
                  "{\"n\":%zu,\"mean\":%.6g,\"sd\":%.6g,\"ci95\":%.6g,\"min\":%.6g,\"p05\":%.6g,\"median\":%.6g,\"p95\":%.6g,\"max\":%.6g}",
                  s.size(), mean, sd, ci, s.front(), s[size_t(0.05 * double(s.size() - 1))], s[s.size() / 2],
                  s[size_t(0.95 * double(s.size() - 1))], s.back());
    return buf;
  }
};

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: furrow-montecarlo scenario.json N [--threads T] [--out runs.jsonl] [--stanley] [--seed0 S]\n");
    return 2;
  }
  const Scenario base = loadScenario(argv[1]);
  const int N = std::atoi(argv[2]);
  int threads = int(std::max(1u, std::thread::hardware_concurrency() / 2));
  std::string out;
  bool stanley = false;
  uint64_t seed0 = 1000;
  for (int i = 3; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--threads") && i + 1 < argc) threads = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
    else if (!std::strcmp(argv[i], "--stanley")) stanley = true;
    else if (!std::strcmp(argv[i], "--seed0") && i + 1 < argc) seed0 = std::stoull(argv[++i]);
  }
  std::atomic<int> next{0};
  std::mutex mu;
  std::vector<Metrics> results(static_cast<size_t>(N), Metrics{});
  std::ofstream f;
  if (!out.empty()) f.open(out);
  auto worker = [&]() {
    for (;;) {
      const int k = next++;
      if (k >= N) break;
      Scenario s = base;
      s.seed = seed0 + uint64_t(k);
      s.randomise = true;
      if (stanley) s.tracker = furrow::TrackerType::Stanley;
      Simulator sim(s);
      sim.runToEnd();
      results[size_t(k)] = sim.metrics();
      std::lock_guard<std::mutex> lock(mu);
      if (f) {
        std::string j = metricsToJson(sim.metrics(), sim.scenario());
        j.erase(std::remove(j.begin(), j.end(), '\n'), j.end());
        f << j << '\n';
      }
    }
  };
  std::vector<std::thread> pool;
  for (int i = 0; i < threads; ++i) pool.emplace_back(worker);
  for (auto& t : pool) t.join();

  Stat coverage, xteRms, xteP95, posRms, nees, timeS, missed, dbl, fence, stopD, completed, collisions, pausesObs;
  for (const auto& m : results) {
    coverage.add(m.coverage);
    xteRms.add(m.xteRms);
    xteP95.add(m.xteP95);
    posRms.add(m.posErrRms);
    nees.add(m.neesMean);
    timeS.add(m.time);
    missed.add(m.missedArea);
    dbl.add(m.doubleCutFraction);
    fence.add(m.maxFenceExcursion);
    completed.add(m.completed ? 1 : 0);
    collisions.add(m.collisions > 0 ? 1 : 0);
    pausesObs.add(m.pausesObstacle);
    for (double d : m.stopDistances) stopD.add(d);
  }
  std::printf("{\n  \"scenario\": \"%s\",\n  \"runs\": %d,\n  \"tracker\": \"%s\",\n", base.name.c_str(), N, stanley ? "stanley" : "pure_pursuit");
  std::printf("  \"completed\": %s,\n  \"coverage\": %s,\n  \"missedArea_m2\": %s,\n  \"doubleCutFraction\": %s,\n", completed.summary().c_str(),
              coverage.summary().c_str(), missed.summary().c_str(), dbl.summary().c_str());
  std::printf("  \"xteRms_m\": %s,\n  \"xteP95_m\": %s,\n  \"posErrRms_m\": %s,\n  \"neesMean\": %s,\n", xteRms.summary().c_str(),
              xteP95.summary().c_str(), posRms.summary().c_str(), nees.summary().c_str());
  std::printf("  \"time_s\": %s,\n  \"maxFenceExcursion_m\": %s,\n  \"stopDistance_m\": %s,\n  \"anyCollision\": %s,\n  \"obstaclePauses\": %s\n}\n",
              timeS.summary().c_str(), fence.summary().c_str(), stopD.summary().c_str(), collisions.summary().c_str(), pausesObs.summary().c_str());
  return 0;
}
