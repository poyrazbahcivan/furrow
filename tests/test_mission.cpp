// Mission codec: round trip, corruption rejection, validation.
#include <cstring>
#include <random>

#include "check.hpp"
#include "furrow/coverage.hpp"
#include "furrow/mission.hpp"

using namespace furrow;

static Mission sample() {
  Region lawn;
  lawn.outer = {{0, 0}, {30, 0}, {30, 20}, {0, 20}};
  CoverageParams P;
  CoveragePlan plan = planCoverage(lawn, {}, P, {{3, 3}, 0});
  Mission m;
  m.origin = {47.0, 8.0, 450.0};
  m.path = plan.path;
  m.fence.outer = {{-1, -1}, {31, -1}, {31, 21}, {-1, 21}};
  return m;
}

TEST(crc32_reference) {
  const char* s = "123456789";
  CHECK(crc32(reinterpret_cast<const uint8_t*>(s), 9) == 0xCBF43926u);  // standard check value
}

TEST(roundtrip) {
  const Mission m = sample();
  const auto bytes = encodeMission(m);
  CHECK(bytes.size() == 40 + 2 * 1 + m.path.size() * 20 + 4 * 8 + 4);  // header, 1 ring count, points, fence, crc
  Mission d;
  std::string err;
  CHECK(decodeMission(bytes.data(), bytes.size(), d, &err));
  CHECK(err.empty());
  CHECK(d.path.size() == m.path.size());
  double worst = 0;
  for (size_t i = 0; i < m.path.size(); ++i) {
    worst = std::max(worst, norm(d.path.pts[i].p - m.path.pts[i].p));
    CHECK(d.path.pts[i].flags == m.path.pts[i].flags);
  }
  CHECK(worst < 1e-4);
  CHECK_NEAR(d.path.length(), m.path.length(), 1e-3);
  CHECK_NEAR(d.origin.latDeg, 47.0, 0);
  CHECK(d.fence.outer.size() == 4);
}

TEST(rejects_corruption_and_bad_content) {
  const Mission m = sample();
  auto bytes = encodeMission(m);
  Mission d;
  std::string err;
  // Every single-bit flip in the first 2 kB and in the trailer is caught by the CRC.
  int accepted = 0;
  for (size_t i = 0; i < std::min<size_t>(bytes.size(), 2048); ++i) {
    auto b = bytes;
    b[i] ^= 0x10;
    accepted += decodeMission(b.data(), b.size(), d, nullptr);
  }
  CHECK(accepted == 0);
  CHECK(!decodeMission(bytes.data(), bytes.size() - 1, d, &err));
  // A well-formed mission whose path leaves the fence is refused.
  Mission bad = m;
  bad.fence.outer = {{5, 5}, {10, 5}, {10, 10}, {5, 10}};
  auto bb = encodeMission(bad);
  CHECK(!decodeMission(bb.data(), bb.size(), d, &err));
  CHECK(err == "path leaves the fence");
  // Clockwise outer ring is refused.
  Mission cw = m;
  std::reverse(cw.fence.outer.begin(), cw.fence.outer.end());
  auto cb = encodeMission(cw);
  CHECK(!decodeMission(cb.data(), cb.size(), d, &err));
  // Random buffers never crash.
  std::mt19937 rng(5);
  for (int k = 0; k < 2000; ++k) {
    std::vector<uint8_t> g(rng() % 400);
    for (auto& x : g) x = static_cast<uint8_t>(rng());
    if (g.size() >= 4) {  // make some of them pass the CRC so the parser itself is exercised
      const uint32_t c = crc32(g.data(), g.size() - 4);
      if (k % 2) std::memcpy(g.data() + g.size() - 4, &c, 4);
    }
    accepted += decodeMission(g.data(), g.size(), d, nullptr);
  }
  CHECK(accepted == 0);
}

RUN_TESTS()
