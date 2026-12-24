#include "furrow/mission.hpp"

#include <cmath>
#include <cstring>

namespace furrow {
namespace {

constexpr uint32_t kMagic = 0x4D575246u;  // "FRWM"
constexpr uint16_t kVersion = 1;
constexpr uint32_t kMaxPoints = 200000;
constexpr uint16_t kMaxRings = 64;
constexpr uint16_t kMaxVerts = 4096;

struct Writer {
  std::vector<uint8_t> b;
  template <class T> void put(T v) {
    uint8_t tmp[sizeof(T)];
    std::memcpy(tmp, &v, sizeof(T));  // host is little-endian (x86, Xtensa, ARM, WASM)
    b.insert(b.end(), tmp, tmp + sizeof(T));
  }
};

struct Reader {
  const uint8_t* p;
  size_t n, i = 0;
  bool ok = true;
  template <class T> T get() {
    T v{};
    if (i + sizeof(T) > n) {
      ok = false;
      return v;
    }
    std::memcpy(&v, p + i, sizeof(T));
    i += sizeof(T);
    return v;
  }
};

bool fail(std::string* err, const char* why) {
  if (err) *err = why;
  return false;
}

}  // namespace

uint32_t crc32(const uint8_t* d, size_t n, uint32_t crc) {
  crc = ~crc;
  for (size_t i = 0; i < n; ++i) {
    crc ^= d[i];
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

std::vector<uint8_t> encodeMission(const Mission& m) {
  Writer w;
  std::vector<const Ring*> rings;
  rings.push_back(&m.fence.outer);
  for (const auto& h : m.fence.holes) rings.push_back(&h);
  w.put(kMagic);
  w.put(kVersion);
  w.put(uint16_t(0));
  w.put(m.origin.latDeg);
  w.put(m.origin.lonDeg);
  w.put(m.origin.h);
  w.put(static_cast<uint32_t>(m.path.size()));
  w.put(static_cast<uint16_t>(rings.size()));
  w.put(uint16_t(0));
  for (const Ring* r : rings) w.put(static_cast<uint16_t>(r->size()));
  for (const auto& q : m.path.pts) {
    w.put(static_cast<float>(q.p.x));
    w.put(static_cast<float>(q.p.y));
    w.put(static_cast<float>(q.heading));
    w.put(static_cast<float>(q.curvature));
    const double mm = std::round(std::fmax(0.0, std::fmin(65.535, q.speed)) * 1000.0);
    w.put(static_cast<uint16_t>(mm));
    w.put(q.flags);
    w.put(uint8_t(0));
  }
  for (const Ring* r : rings)
    for (const auto& v : *r) {
      w.put(static_cast<float>(v.x));
      w.put(static_cast<float>(v.y));
    }
  w.put(crc32(w.b.data(), w.b.size()));
  return w.b;
}

bool decodeMission(const uint8_t* data, size_t n, Mission& out, std::string* err) {
  if (n < 48) return fail(err, "too short");
  uint32_t stored;
  std::memcpy(&stored, data + n - 4, 4);
  if (crc32(data, n - 4) != stored) return fail(err, "crc mismatch");
  Reader r{data, n - 4};
  if (r.get<uint32_t>() != kMagic) return fail(err, "bad magic");
  if (r.get<uint16_t>() != kVersion) return fail(err, "unsupported version");
  r.get<uint16_t>();
  Mission m;
  m.origin.latDeg = r.get<double>();
  m.origin.lonDeg = r.get<double>();
  m.origin.h = r.get<double>();
  if (!(std::fabs(m.origin.latDeg) <= 90 && std::fabs(m.origin.lonDeg) <= 180 && std::isfinite(m.origin.h)))
    return fail(err, "bad origin");
  const uint32_t np = r.get<uint32_t>();
  const uint16_t nr = r.get<uint16_t>();
  r.get<uint16_t>();
  if (np < 2 || np > kMaxPoints) return fail(err, "bad point count");
  if (nr < 1 || nr > kMaxRings) return fail(err, "bad ring count");
  std::vector<uint16_t> counts(nr);
  size_t totalVerts = 0;
  for (auto& c : counts) {
    c = r.get<uint16_t>();
    if (c < 3 || c > kMaxVerts) return fail(err, "bad ring size");
    totalVerts += c;
  }
  if (!r.ok || r.i + size_t(np) * 20 + totalVerts * 8 != r.n) return fail(err, "size mismatch");
  m.path.pts.reserve(np);
  for (uint32_t i = 0; i < np; ++i) {
    const float e = r.get<float>(), no = r.get<float>(), h = r.get<float>(), k = r.get<float>();
    const uint16_t sp = r.get<uint16_t>();
    const uint8_t fl = r.get<uint8_t>();
    r.get<uint8_t>();
    if (!(std::isfinite(e) && std::isfinite(no) && std::isfinite(h) && std::isfinite(k)) || std::fabs(k) > 10)
      return fail(err, "non-finite or impossible path point");
    m.path.append({e, no}, h, k, fl);
    m.path.pts.back().speed = sp / 1000.0;
  }
  for (uint16_t ri = 0; ri < nr; ++ri) {
    Ring ring;
    ring.reserve(counts[ri]);
    for (uint16_t v = 0; v < counts[ri]; ++v) {
      const float x = r.get<float>(), y = r.get<float>();
      if (!(std::isfinite(x) && std::isfinite(y))) return fail(err, "non-finite fence vertex");
      ring.push_back({x, y});
    }
    if (ri == 0) m.fence.outer = std::move(ring);
    else m.fence.holes.push_back(std::move(ring));
  }
  if (!r.ok) return fail(err, "truncated");
  if (signedArea(m.fence.outer) <= 0) return fail(err, "fence outer ring must be counter-clockwise");
  for (const auto& h : m.fence.holes)
    if (signedArea(h) >= 0) return fail(err, "fence holes must be clockwise");
  // Every path point must lie inside the keep-in fence: the mower refuses a mission that leaves it.
  for (const auto& q : m.path.pts)
    if (signedDistance(m.fence, q.p).d < 0) return fail(err, "path leaves the fence");
  out = std::move(m);
  return true;
}

}  // namespace furrow
