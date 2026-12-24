#include "furrow/dubins.hpp"

#include <algorithm>
#include <cmath>

namespace furrow {
namespace {

double mod2pi(double a) {
  a = std::fmod(a, 2 * kPi);
  return a < 0 ? a + 2 * kPi : a;
}

enum Seg { L, S, R };
constexpr Seg kWords[6][3] = {{L, S, L}, {L, S, R}, {R, S, L}, {R, S, R}, {R, L, R}, {L, R, L}};

// Advance a normalised pose (unit radius) along one segment of normalised length t.
void advance(double& x, double& y, double& th, Seg s, double t) {
  switch (s) {
    case L:
      x += std::sin(th + t) - std::sin(th);
      y += -std::cos(th + t) + std::cos(th);
      th += t;
      break;
    case R:
      x += -std::sin(th - t) + std::sin(th);
      y += std::cos(th - t) - std::cos(th);
      th -= t;
      break;
    case S:
      x += std::cos(th) * t;
      y += std::sin(th) * t;
      break;
  }
}

bool solve(DubinsWord w, double a, double b, double d, std::array<double, 3>& out) {
  const double sa = std::sin(a), sb = std::sin(b), ca = std::cos(a), cb = std::cos(b);
  const double cab = std::cos(a - b);
  const double d2 = d * d;
  switch (w) {
    case DubinsWord::LSL: {
      const double psq = 2 + d2 - 2 * cab + 2 * d * (sa - sb);
      if (psq < 0) return false;
      const double t1 = std::atan2(cb - ca, d + sa - sb);
      out = {mod2pi(t1 - a), std::sqrt(psq), mod2pi(b - t1)};
      return true;
    }
    case DubinsWord::RSR: {
      const double psq = 2 + d2 - 2 * cab + 2 * d * (sb - sa);
      if (psq < 0) return false;
      const double t1 = std::atan2(ca - cb, d - sa + sb);
      out = {mod2pi(a - t1), std::sqrt(psq), mod2pi(t1 - b)};
      return true;
    }
    case DubinsWord::LSR: {
      const double psq = -2 + d2 + 2 * cab + 2 * d * (sa + sb);
      if (psq < 0) return false;
      const double p = std::sqrt(psq);
      const double t0 = std::atan2(-ca - cb, d + sa + sb) - std::atan2(-2.0, p);
      out = {mod2pi(t0 - a), p, mod2pi(t0 - mod2pi(b))};
      return true;
    }
    case DubinsWord::RSL: {
      const double psq = -2 + d2 + 2 * cab - 2 * d * (sa + sb);
      if (psq < 0) return false;
      const double p = std::sqrt(psq);
      const double t0 = std::atan2(ca + cb, d - sa - sb) - std::atan2(2.0, p);
      out = {mod2pi(a - t0), p, mod2pi(b - t0)};
      return true;
    }
    case DubinsWord::RLR: {
      const double t0 = (6. - d2 + 2 * cab + 2 * d * (sa - sb)) / 8.;
      if (std::fabs(t0) > 1) return false;
      const double phi = std::atan2(ca - cb, d - sa + sb);
      const double p = mod2pi(2 * kPi - std::acos(t0));
      const double t = mod2pi(a - phi + mod2pi(p / 2.));
      out = {t, p, mod2pi(a - b - t + mod2pi(p))};
      return true;
    }
    case DubinsWord::LRL: {
      const double t0 = (6. - d2 + 2 * cab + 2 * d * (sb - sa)) / 8.;
      if (std::fabs(t0) > 1) return false;
      const double phi = std::atan2(ca - cb, d + sa - sb);
      const double p = mod2pi(2 * kPi - std::acos(t0));
      const double t = mod2pi(-a - phi + p / 2.);
      out = {t, p, mod2pi(mod2pi(b) - a - t + mod2pi(p))};
      return true;
    }
  }
  return false;
}

}  // namespace

std::vector<DubinsPath> dubinsAll(const Pose2& q0, const Pose2& q1, double rho) {
  std::vector<DubinsPath> out;
  const double dx = q1.p.x - q0.p.x, dy = q1.p.y - q0.p.y;
  const double D = std::hypot(dx, dy);
  const double d = D / rho;
  const double theta = d > 0 ? mod2pi(std::atan2(dy, dx)) : 0;
  const double a = mod2pi(q0.heading - theta);
  const double b = mod2pi(q1.heading - theta);
  for (int w = 0; w < 6; ++w) {
    DubinsPath p;
    p.start = q0;
    p.rho = rho;
    p.word = static_cast<DubinsWord>(w);
    if (solve(p.word, a, b, d, p.seg)) out.push_back(p);
  }
  std::sort(out.begin(), out.end(), [](const DubinsPath& x, const DubinsPath& y) { return x.length() < y.length(); });
  return out;
}

bool dubinsShortest(const Pose2& a, const Pose2& b, double rho, DubinsPath* out) {
  auto all = dubinsAll(a, b, rho);
  if (all.empty()) return false;
  *out = all.front();
  return true;
}

Pose2 DubinsPath::sample(double s) const {
  double t = std::clamp(s, 0.0, length()) / rho;
  double x = 0, y = 0, th = start.heading;
  const auto& types = kWords[static_cast<int>(word)];
  for (int i = 0; i < 3 && t > 0; ++i) {
    const double step = std::min(t, seg[i]);
    advance(x, y, th, types[i], step);
    t -= step;
  }
  return {{start.p.x + x * rho, start.p.y + y * rho}, wrapAngle(th)};
}

std::vector<Pose2> DubinsPath::sampleAll(double step, std::vector<double>* curv) const {
  std::vector<Pose2> out;
  const double L = length();
  const int n = std::max(1, static_cast<int>(std::ceil(L / step)));
  const auto& types = kWords[static_cast<int>(word)];
  for (int i = 0; i <= n; ++i) {
    const double s = L * i / n;
    out.push_back(sample(s));
    if (curv) {
      double t = s / rho, acc = 0;
      int k = 0;
      while (k < 2 && t > acc + seg[k]) acc += seg[k++];
      const Seg sg = types[k];
      curv->push_back(sg == L ? 1.0 / rho : sg == R ? -1.0 / rho : 0.0);
    }
  }
  return out;
}

}  // namespace furrow
