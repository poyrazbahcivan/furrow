#include "furrow/coverage.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

#include "furrow/dubins.hpp"

namespace furrow {
namespace {

bool inAny(const std::vector<Region>& regs, Vec2 p) {
  for (const auto& r : regs)
    if (pointInRegion(r, p)) return true;
  return false;
}

// Uniformly resample a closed ring starting at vertex `startIdx`, returning poses with curvature.
struct LoopSample {
  Vec2 p;
  double heading, curvature;
};
std::vector<LoopSample> resampleLoop(const Ring& ring, size_t startIdx, double step) {
  const size_t n = ring.size();
  std::vector<Vec2> pts;
  double carry = 0;
  pts.push_back(ring[startIdx]);
  for (size_t k = 0; k < n; ++k) {
    const Vec2 a = ring[(startIdx + k) % n], b = ring[(startIdx + k + 1) % n];
    const double L = norm(b - a);
    double t = step - carry;
    while (t <= L) {
      pts.push_back(a + (b - a) * (t / L));
      t += step;
    }
    carry = L - (t - step);
  }
  if (norm(pts.back() - pts.front()) > step * 0.3) pts.push_back(pts.front());
  const size_t m = pts.size();
  std::vector<LoopSample> out(m);
  for (size_t i = 0; i < m; ++i) {
    // Cyclic neighbours (the last point duplicates the first).
    const Vec2 prev = pts[i == 0 ? m - 2 : i - 1];
    const Vec2 next = pts[i == m - 1 ? 1 : i + 1];
    const Vec2 cur = pts[i];
    out[i].p = cur;
    out[i].heading = std::atan2(next.y - prev.y, next.x - prev.x);
    const double ab = norm(cur - prev), bc = norm(next - cur), ca = norm(prev - next);
    const double den = ab * bc * ca;
    out[i].curvature = den > 1e-12 ? 2.0 * cross(cur - prev, next - cur) / den : 0.0;
  }
  return out;
}

struct Seg1D {
  double xa, xb;  // rotated frame, xa < xb
  double y;
  int line;
  int cell = -1;
};

// Scanline intersection of the (rotated) interior with horizontal lines.
std::vector<std::vector<Seg1D>> scanlines(const std::vector<Region>& rot, double spacing) {
  double ymin = std::numeric_limits<double>::infinity(), ymax = -ymin;
  for (const auto& r : rot)
    for (auto v : r.outer) {
      ymin = std::min(ymin, v.y);
      ymax = std::max(ymax, v.y);
    }
  std::vector<std::vector<Seg1D>> lines;
  if (!(ymax > ymin)) return lines;
  const int n = std::max(1, static_cast<int>(std::ceil((ymax - ymin) / spacing - 1e-9)));
  const double step = (ymax - ymin) / n;
  for (int k = 0; k < n; ++k) {
    const double y = ymin + step * (k + 0.5);
    std::vector<double> xs;
    auto scanRing = [&](const Ring& ring) {
      const size_t m = ring.size();
      for (size_t i = 0; i < m; ++i) {
        const Vec2 a = ring[i], b = ring[(i + 1) % m];
        if ((a.y > y) != (b.y > y)) xs.push_back(a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y));
      }
    };
    std::vector<Seg1D> segs;
    for (const auto& r : rot) {
      xs.clear();
      scanRing(r.outer);
      for (const auto& h : r.holes) scanRing(h);
      std::sort(xs.begin(), xs.end());
      for (size_t i = 0; i + 1 < xs.size(); i += 2)
        if (xs[i + 1] - xs[i] > 0.05) segs.push_back({xs[i], xs[i + 1], y, k});
    }
    std::sort(segs.begin(), segs.end(), [](const Seg1D& a, const Seg1D& b) { return a.xa < b.xa; });
    lines.push_back(std::move(segs));
  }
  return lines;
}

std::vector<Region> rotateRegions(const std::vector<Region>& in, double t) {
  std::vector<Region> out = in;
  for (auto& r : out) {
    for (auto& v : r.outer) v = rotate(v, t);
    for (auto& h : r.holes)
      for (auto& v : h) v = rotate(v, t);
  }
  return out;
}

double sweepCost(const std::vector<Region>& interior, double angle, double spacing, double turnCost) {
  const auto lines = scanlines(rotateRegions(interior, -angle), spacing);
  double cost = 0;
  for (const auto& l : lines)
    for (const auto& s : l) cost += (s.xb - s.xa) + turnCost;
  return cost;
}

int buildCells(std::vector<std::vector<Seg1D>>& lines) {
  int nextCell = 0;
  auto overlaps = [](const Seg1D& a, const Seg1D& b) { return std::min(a.xb, b.xb) > std::max(a.xa, b.xa); };
  for (size_t k = 0; k < lines.size(); ++k) {
    for (auto& s : lines[k]) {
      if (k == 0) {
        s.cell = nextCell++;
        continue;
      }
      int nPrev = 0;
      Seg1D* prev = nullptr;
      for (auto& p : lines[k - 1])
        if (overlaps(p, s)) {
          ++nPrev;
          prev = &p;
        }
      if (nPrev == 1) {
        int nNext = 0;
        for (auto& q : lines[k])
          if (overlaps(*prev, q)) ++nNext;
        if (nNext == 1) {
          s.cell = prev->cell;
          continue;
        }
      }
      s.cell = nextCell++;
    }
  }
  return nextCell;
}

class Builder {
 public:
  Builder(const CoverageParams& p, const std::vector<Region>& clear, const std::vector<Region>& front)
      : P(p), clear_(clear), front_(front) {}

  Path path;
  CoverageStats stats;
  Pose2 pose;

  void appendPose(Vec2 p, double h, double k, uint8_t flags) { path.append(p, h, k, flags); pose = {p, h}; }

  // Shortest clearance-checked Dubins path from `from` to `to`; returns its length or -1.
  double feasibleDubins(const Pose2& from, const Pose2& to, bool checkStart, std::vector<Pose2>* samplesOut,
                        std::vector<double>* curvOut) const {
    for (const auto& d : dubinsAll(from, to, P.minTurnRadius)) {
      std::vector<double> curv;
      auto samples = d.sampleAll(P.step, &curv);
      bool ok = true;
      for (size_t i = 1; i < samples.size() && ok; ++i)
        if ((checkStart || double(i) * P.step > 2.0) &&
            (!inAny(clear_, samples[i].p) ||
             !inAny(front_, samples[i].p + unit(samples[i].heading) * P.frontOverhang)))
          ok = false;
      if (!ok) continue;
      if (samplesOut) *samplesOut = std::move(samples);
      if (curvOut) *curvOut = std::move(curv);
      return d.length();
    }
    return -1;
  }

  // Connect current pose to `to`. Returns true if a clearance-checked Dubins path was used.
  bool connect(const Pose2& to, uint8_t flags, bool checkStart = true) {
    if (path.empty()) {
      appendPose(pose.p, pose.heading, 0, flags);
    }
    if (norm(to.p - pose.p) < 1e-3 && std::fabs(wrapAngle(to.heading - pose.heading)) < 1e-3) return true;
    {
      std::vector<Pose2> samples;
      std::vector<double> curv;
      if (feasibleDubins(pose, to, checkStart, &samples, &curv) >= 0) {
        for (size_t i = 1; i < samples.size(); ++i) appendPose(samples[i].p, samples[i].heading, curv[i], flags);
        return true;
      }
    }
    // Fallback: shortest polyline through the clearance region (visibility graph).
    ++stats.transitFallbacks;
    auto route = visibilityRoute(pose.p, to.p);
    for (size_t i = 1; i < route.size(); ++i) {
      const Vec2 a = route[i - 1], b = route[i];
      const double L = norm(b - a);
      const double h = std::atan2(b.y - a.y, b.x - a.x);
      const int n = std::max(1, static_cast<int>(std::ceil(L / P.step)));
      for (int j = 1; j <= n; ++j) appendPose(a + (b - a) * (double(j) / n), h, 0, kFlagTransit);
    }
    pose.heading = to.heading;
    return false;
  }

  void straight(Vec2 a, Vec2 b, uint8_t flags) {
    const double L = norm(b - a);
    const double h = std::atan2(b.y - a.y, b.x - a.x);
    const int n = std::max(1, static_cast<int>(std::ceil(L / P.step)));
    for (int j = 0; j <= n; ++j) appendPose(a + (b - a) * (double(j) / n), h, 0, flags);
  }

 private:
  const CoverageParams& P;
  const std::vector<Region>& clear_;
  const std::vector<Region>& front_;

  bool segmentClear(Vec2 a, Vec2 b) const {
    for (const auto& r : clear_) {
      auto crosses = [&](const Ring& ring) {
        const size_t m = ring.size();
        for (size_t i = 0; i < m; ++i) {
          const Vec2 c = ring[i], d = ring[(i + 1) % m];
          // Ignore shared endpoints (graph nodes are ring vertices).
          if (norm(c - a) < 1e-6 || norm(c - b) < 1e-6 || norm(d - a) < 1e-6 || norm(d - b) < 1e-6) continue;
          if (segmentsIntersect(a, b, c, d)) return true;
        }
        return false;
      };
      if (crosses(r.outer)) return false;
      for (const auto& h : r.holes)
        if (crosses(h)) return false;
    }
    return inAny(clear_, (a + b) * 0.5);
  }

  std::vector<Vec2> visibilityRoute(Vec2 from, Vec2 to) const {
    std::vector<Vec2> nodes{from, to};
    for (const auto& r : clear_) {
      for (auto v : simplifyRing(r.outer, 0.1)) nodes.push_back(v);
      for (const auto& h : r.holes)
        for (auto v : simplifyRing(h, 0.1)) nodes.push_back(v);
    }
    const size_t n = nodes.size();
    std::vector<double> dist(n, std::numeric_limits<double>::infinity());
    std::vector<int> prev(n, -1);
    std::vector<char> done(n, 0);
    using Item = std::pair<double, size_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
    dist[0] = 0;
    pq.push({0, 0});
    while (!pq.empty()) {
      auto [d, u] = pq.top();
      pq.pop();
      if (done[u]) continue;
      done[u] = 1;
      if (u == 1) break;
      for (size_t v = 0; v < n; ++v) {
        if (done[v] || v == u) continue;
        const double nd = d + norm(nodes[v] - nodes[u]);
        if (nd >= dist[v]) continue;
        if (!segmentClear(nodes[u], nodes[v])) continue;
        dist[v] = nd;
        prev[v] = static_cast<int>(u);
        pq.push({nd, v});
      }
    }
    std::vector<Vec2> route;
    if (prev[1] < 0) return {from, to};  // disconnected: straight line, flagged by the caller's stats
    for (int v = 1; v >= 0; v = prev[v]) route.push_back(nodes[v]);
    std::reverse(route.begin(), route.end());
    return route;
  }
};

// Row order inside a cell for a vehicle that cannot turn into the adjacent row.
// "Lands" (racetrack) pattern: in blocks of 2m rows go out on row i and back on row i+m, so every
// turn spans m or m-1 rows (>= `need`, one turning diameter) and is a plain U-turn. Blocks
// alternate normal/mirrored so the step between blocks also spans m+1 rows. Leftover rows fall
// back to a smaller land if possible, else adjacent rows (bulb turns, the headland is sized for them).
std::vector<int> landsOrder(int n, int need) {
  std::vector<int> order;
  if (need <= 1 || n < 2 * (need + 1)) {
    for (int i = 0; i < n; ++i) order.push_back(i);
    return order;
  }
  const int m = need + 1;
  int b = 0;
  bool mirrored = false;
  while (n - b >= 2 * m) {
    for (int i = 0; i < m; ++i) {
      if (!mirrored) { order.push_back(b + i); order.push_back(b + m + i); }
      else { order.push_back(b + m + i); order.push_back(b + i); }
    }
    b += 2 * m;
    mirrored = !mirrored;
  }
  const int k = n - b;
  const int mm = (k + 1) / 2;
  if (k >= 2 && mm - 1 >= need) {
    for (int i = 0; i < mm; ++i) {
      if (b + i < n) order.push_back(b + i);
      if (b + mm + i < n) order.push_back(b + mm + i);
    }
  } else {
    for (int i = b; i < n; ++i) order.push_back(i);
  }
  return order;
}

size_t nearestVertex(const Ring& r, Vec2 p) {
  size_t best = 0;
  double bd = std::numeric_limits<double>::infinity();
  for (size_t i = 0; i < r.size(); ++i) {
    const double d = norm(r[i] - p);
    if (d < bd) {
      bd = d;
      best = i;
    }
  }
  return best;
}

}  // namespace

int requiredHeadlandPasses(const CoverageParams& p) {
  const double w = p.toolWidth - p.overlap;
  const double ext = w / 2;  // swaths are extended this far into the headland
  DubinsPath d;
  dubinsShortest({{0, 0}, 0}, {{0, w}, kPi}, p.minTurnRadius, &d);
  double maxX = 0;
  for (const auto& s : d.sampleAll(0.02)) maxX = std::max(maxX, s.p.x);
  const double depth = ext + maxX + w / 2;  // turn must keep the deck centre w/2 from the edge
  return std::max(1, static_cast<int>(std::ceil(depth / w - 1e-9)));
}

CoveragePlan planCoverage(const Region& lawnIn, const std::vector<Ring>& noGo, const CoverageParams& P, Pose2 start) {
  CoveragePlan plan;
  Region lawn = lawnIn;
  normalise(lawn);
  if (lawn.outer.size() < 3 || regionArea(lawn) < 1.0) {
    plan.error = "lawn polygon is empty";
    return plan;
  }
  const double w = P.toolWidth - P.overlap;
  if (w <= 0.05) {
    plan.error = "overlap must be smaller than the tool width";
    return plan;
  }

  // 1. Mowable area.
  std::vector<Region> noGoRegions;
  for (const auto& r : noGo)
    if (r.size() >= 3) noGoRegions.push_back(Region{r, {}});
  std::vector<Ring> inflated;
  for (const auto& r : offsetRegions(noGoRegions, P.noGoMargin)) inflated.push_back(r.outer);
  plan.mowable = subtractRings({lawn}, inflated);
  if (plan.mowable.empty()) {
    plan.error = "no mowable area after removing no-go zones";
    return plan;
  }
  for (const auto& r : plan.mowable) plan.stats.mowableArea += regionArea(r);

  // 2. Headland depth and clearance region for turns.
  const int H = std::max(P.headlandPasses, requiredHeadlandPasses(P));
  plan.stats.headlandPasses = H;
  const auto clear = offsetRegions(plan.mowable, -(w / 2 - 0.05));

  // 3. Interior and sweep angle.
  plan.interior = offsetRegions(plan.mowable, -H * w);
  double angle = P.sweepAngle;
  if (angle < 0) {
    double best = std::numeric_limits<double>::infinity();
    for (int deg = 0; deg < 180; deg += 2) {
      const double c = sweepCost(plan.interior, deg * kPi / 180, w, P.turnCostMetres);
      if (c < best) {
        best = c;
        angle = deg * kPi / 180;
      }
    }
    const double coarse = angle;
    for (double dd = -2.0; dd <= 2.0; dd += 0.25) {
      const double a = coarse + dd * kPi / 180;
      const double c = sweepCost(plan.interior, a, w, P.turnCostMetres);
      if (c < best) {
        best = c;
        angle = a;
      }
    }
  }
  plan.stats.sweepAngle = angle;

  // Region the front bumper may occupy: lawn grown by the allowed overhang, minus no-go zones.
  const auto frontRegion = subtractRings(offsetRegions({lawn}, P.maxOverhang), noGo);
  Builder B(P, clear, frontRegion);
  B.pose = start;

  // 4. Headland loops, outermost first. Outer boundary is driven clockwise and islands
  // counter-clockwise so the right-side discharge chute throws clippings away from edges.
  for (int k = 0; k < H; ++k) {
    auto rings = roundCorners(offsetRegions(plan.mowable, -(k + 0.5) * w), P.minTurnRadius);
    for (const auto& reg : rings) {
      std::vector<Ring> loops;
      Ring outer = reg.outer;
      std::reverse(outer.begin(), outer.end());
      loops.push_back(outer);
      for (auto h : reg.holes) {
        std::reverse(h.begin(), h.end());
        loops.push_back(h);
      }
      for (const auto& loop : loops) {
        if (loop.size() < 3 || std::fabs(signedArea(loop)) < 0.5) continue;
        // Entry point: among loop samples near the machine, the one reached by the shortest
        // Dubins path (the nearest point is often "behind" and would force a full loop).
        auto all = resampleLoop(loop, nearestVertex(loop, B.pose.p), P.step);
        if (all.size() < 4) continue;
        all.pop_back();  // drop the closing duplicate
        double dMin = 1e18;
        for (const auto& q : all) dMin = std::min(dMin, norm(q.p - B.pose.p));
        size_t entry = 0;
        double bestLen = 1e18;
        const bool check = !B.path.empty();
        for (size_t i = 0; i < all.size(); i += 2) {
          if (norm(all[i].p - B.pose.p) > dMin + 8.0) continue;
          DubinsPath dp;
          if (!dubinsShortest(B.pose, {all[i].p, all[i].heading}, P.minTurnRadius, &dp)) continue;
          if (dp.length() >= bestLen) continue;  // cheap bound before the clearance check
          const double L = B.feasibleDubins(B.pose, {all[i].p, all[i].heading}, check, nullptr, nullptr);
          if (L >= 0 && L < bestLen) {
            bestLen = L;
            entry = i;
          }
        }
        std::vector<LoopSample> samples(all.begin() + long(entry), all.end());
        samples.insert(samples.end(), all.begin(), all.begin() + long(entry));
        samples.push_back(samples.front());
        B.connect({samples[0].p, samples[0].heading}, kFlagTransit | kFlagCut, !B.path.empty());
        for (const auto& s : samples) B.appendPose(s.p, s.heading, s.curvature, kFlagCut | kFlagHeadland);
        // Overlap the loop closure by one sample step to avoid an uncut notch.
        if (samples.size() > 2) B.appendPose(samples[1].p, samples[1].heading, samples[1].curvature, kFlagCut | kFlagHeadland);
      }
    }
  }

  // 5. Interior swaths grouped into boustrophedon cells.
  auto rot = rotateRegions(plan.interior, -angle);
  auto lines = scanlines(rot, w);
  const int nCells = buildCells(lines);
  plan.stats.cells = nCells;
  std::vector<std::vector<Seg1D>> cells(nCells);
  for (const auto& l : lines)
    for (const auto& s : l) cells[s.cell].push_back(s);
  for (auto& c : cells)
    std::sort(c.begin(), c.end(), [](const Seg1D& a, const Seg1D& b) { return a.line < b.line; });

  const Vec2 dir = unit(angle);
  auto world = [&](double x, double y) { return rotate(Vec2{x, y}, angle); };
  auto extendInside = [&](Vec2 endPt, Vec2 outward) {
    // Push the swath end into the headland by up to w/2 while staying in the clearance region.
    for (double e = w / 2; e > 0.01; e -= 0.05) {
      const Vec2 q = endPt + outward * e;
      if (inAny(clear, q)) return q;
    }
    return endPt;
  };

  std::vector<char> used(nCells, 0);
  for (int done = 0; done < nCells; ++done) {
    // Greedy: nearest entry among unused cells and their 4 entry options.
    int bestCell = -1, bestOpt = 0;
    double bestD = std::numeric_limits<double>::infinity();
    for (int c = 0; c < nCells; ++c) {
      if (used[c] || cells[c].empty()) continue;
      for (int opt = 0; opt < 4; ++opt) {
        const Seg1D& s = (opt & 1) ? cells[c].back() : cells[c].front();
        const bool leftToRight = !(opt & 2);
        const Vec2 entry = world(leftToRight ? s.xa : s.xb, s.y);
        const double d = norm(entry - B.pose.p);
        if (d < bestD) {
          bestD = d;
          bestCell = c;
          bestOpt = opt;
        }
      }
    }
    if (bestCell < 0) break;
    used[bestCell] = 1;
    auto rows = cells[bestCell];
    if (bestOpt & 1) std::reverse(rows.begin(), rows.end());
    // Row spacing of this cell and the number of rows one turning diameter spans.
    const double spacing = rows.size() > 1 ? std::fabs(rows[1].y - rows[0].y) : w;
    const int need = static_cast<int>(std::ceil(2 * P.minTurnRadius / std::max(spacing, 0.05) - 1e-9));
    std::vector<Seg1D> segs;
    for (int idx : landsOrder(static_cast<int>(rows.size()), need)) segs.push_back(rows[size_t(idx)]);
    bool leftToRight = !(bestOpt & 2);
    bool firstInCell = true;
    for (const auto& s : segs) {
      Vec2 a = world(s.xa, s.y), b = world(s.xb, s.y);
      Vec2 fwd = dir;
      if (!leftToRight) {
        std::swap(a, b);
        fwd = dir * -1.0;
      }
      a = extendInside(a, fwd * -1.0);
      b = extendInside(b, fwd);
      const double h = std::atan2(fwd.y, fwd.x);
      const uint8_t tf = firstInCell ? (kFlagTransit | kFlagCut) : (kFlagTurn | kFlagCut);
      B.connect({a, h}, tf, true);
      if (!firstInCell) ++plan.stats.turns;
      B.straight(a, b, kFlagCut | kFlagSwath);
      ++plan.stats.swaths;
      leftToRight = !leftToRight;
      firstInCell = false;
    }
  }

  plan.path = std::move(B.path);
  plan.stats.transitFallbacks = B.stats.transitFallbacks;
  plan.path.computeSpeedProfile(P.speeds);
  plan.stats.pathLength = plan.path.length();
  double t = 0;
  for (size_t i = 1; i < plan.path.size(); ++i) {
    const auto& a = plan.path.pts[i - 1];
    const auto& b = plan.path.pts[i];
    const double ds = b.s - a.s;
    if (b.flags & kFlagCut) plan.stats.cutLength += ds;
    const double v = std::max(0.05, 0.5 * (a.speed + b.speed));
    t += ds / v;
  }
  plan.stats.estimatedTime = t;
  return plan;
}

}  // namespace furrow
