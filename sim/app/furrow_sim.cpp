// furrow-sim: run one scenario, print metrics JSON; optional trajectory CSV and coverage PGM.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "furrow_sim/sim.hpp"

using namespace furrow::sim;

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: furrow-sim scenario.json [--seed N] [--stanley] [--traj out.csv] [--raster out.pgm] [--path out.csv]\n");
    return 2;
  }
  Scenario sc = loadScenario(argv[1]);
  std::string traj, raster, pathOut;
  for (int i = 2; i < argc; ++i) {
    if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) sc.seed = std::stoull(argv[++i]);
    else if (!std::strcmp(argv[i], "--stanley")) sc.tracker = furrow::TrackerType::Stanley;
    else if (!std::strcmp(argv[i], "--randomise")) sc.randomise = true;
    else if (!std::strcmp(argv[i], "--traj") && i + 1 < argc) traj = argv[++i];
    else if (!std::strcmp(argv[i], "--raster") && i + 1 < argc) raster = argv[++i];
    else if (!std::strcmp(argv[i], "--path") && i + 1 < argc) pathOut = argv[++i];
  }
  Simulator sim(sc);
  sim.runToEnd();
  std::printf("%s\n", metricsToJson(sim.metrics(), sim.scenario()).c_str());
  if (!traj.empty()) {
    std::ofstream f(traj);
    f << "t,x,y,psi,ex,ey,epsi,v,steer,xte,mode,blades,safety,pause,detour\n";
    for (const auto& s : sim.trajectory())
      f << s.t << ',' << s.x << ',' << s.y << ',' << s.psi << ',' << s.ex << ',' << s.ey << ',' << s.epsi << ',' << s.v << ','
        << s.steer << ',' << s.xte << ',' << int(s.mode) << ',' << int(s.blades) << ',' << int(s.stateSafety) << ',' << s.pause << ',' << int(s.detour) << '\n';
  }
  if (!pathOut.empty()) {
    std::ofstream f(pathOut);
    f << "s,x,y,heading,curvature,speed,flags\n";
    for (const auto& p : sim.plan().path.pts)
      f << p.s << ',' << p.p.x << ',' << p.p.y << ',' << p.heading << ',' << p.curvature << ',' << p.speed << ',' << int(p.flags) << '\n';
  }
  if (!raster.empty()) {
    std::ofstream f(raster, std::ios::binary);
    f << "P5\n" << sim.rasterW() << ' ' << sim.rasterH() << "\n255\n";
    for (int y = sim.rasterH() - 1; y >= 0; --y)
      for (int x = 0; x < sim.rasterW(); ++x) {
        const uint8_t v = sim.raster()[size_t(y) * sim.rasterW() + x];
        const char c = char(v == 0 ? 0 : v == 1 ? 160 : 255);
        f.write(&c, 1);
      }
  }
  return sim.metrics().completed ? 0 : 1;
}
