// Sensor parsers: NMEA (RTK receiver) and TI mmWave TLV (radar).
#include <cstring>
#include <random>
#include <string>

#include "check.hpp"
#include "furrow/mmwave.hpp"
#include "furrow/nmea.hpp"

using namespace furrow;

static std::string withChecksum(const std::string& body) {
  unsigned c = 0;
  for (char ch : body) c ^= static_cast<unsigned char>(ch);
  char tail[8];
  std::snprintf(tail, sizeof tail, "*%02X\r\n", c);
  return "$" + body + tail;
}

static NmeaSentence feedAll(NmeaParser& p, const std::string& s) {
  NmeaSentence last = NmeaSentence::None;
  for (char c : s) {
    const NmeaSentence r = p.feed(c);
    if (r != NmeaSentence::None) last = r;
  }
  return last;
}

TEST(nmea_checksum_and_coordinates) {
  // Synthetic sentences at a neutral test datum (47 N, 8 E). Checksums computed here, so the test
  // exercises the parser, not a captured log.
  const std::string gga = withChecksum("GNGGA,123519.20,4700.1234567,N,00800.7654321,E,4,31,0.6,412.335,M,47.120,M,1.2,0000");
  CHECK(nmeaChecksumOk(gga.c_str(), gga.size() - 2));
  NmeaParser p;
  CHECK(feedAll(p, gga) == NmeaSentence::Gga);
  const NmeaFix& f = p.fix();
  CHECK(f.ggaValid);
  CHECK(f.quality == 4);
  CHECK(f.satellites == 31);
  CHECK_NEAR(f.latDeg, 47.0 + 0.1234567 / 60.0, 1e-10);
  CHECK_NEAR(f.lonDeg, 8.0 + 0.7654321 / 60.0, 1e-10);
  CHECK_NEAR(f.altM, 412.335 + 47.120, 1e-9);
  CHECK_NEAR(f.utcSeconds, 12 * 3600 + 35 * 60 + 19.2, 1e-6);
  CHECK_NEAR(f.ageS, 1.2, 1e-9);
  CHECK_NEAR(nmeaToDegrees("3345.5000", 'S'), -(33 + 45.5 / 60), 1e-12);
  CHECK_NEAR(nmeaToDegrees("11730.0000", 'W'), -117.5, 1e-12);
}

TEST(nmea_gst_hdt_ths) {
  NmeaParser p;
  CHECK(feedAll(p, withChecksum("GNGST,123519.20,0.012,0.010,0.008,45.0,0.009,0.011,0.020")) == NmeaSentence::Gst);
  CHECK(p.fix().gstValid);
  CHECK_NEAR(p.fix().sigmaLatM, 0.009, 1e-12);
  CHECK_NEAR(p.fix().sigmaLonM, 0.011, 1e-12);
  CHECK(feedAll(p, withChecksum("GNHDT,271.25,T")) == NmeaSentence::Hdt);
  CHECK(p.fix().headingValid);
  CHECK_NEAR(p.fix().headingDeg, 271.25, 1e-12);
  CHECK(feedAll(p, withChecksum("GNTHS,10.50,V")) == NmeaSentence::Ths);
  CHECK(!p.fix().headingValid);  // mode V = invalid
}

TEST(nmea_rejects_corruption) {
  const std::string good = withChecksum("GNGGA,000001.00,4700.0000000,N,00800.0000000,E,5,12,1.0,400.0,M,47.0,M,2.0,0000");
  NmeaParser p;
  CHECK(feedAll(p, good) == NmeaSentence::Gga);
  // Every single printable-character substitution inside the checksummed span must be rejected.
  int rejected = 0, total = 0;
  const size_t star = good.find('*');
  for (size_t i = 1; i < star; ++i) {
    std::string bad = good;
    bad[i] = bad[i] == '7' ? '8' : '7';
    if (bad[i] == good[i]) continue;
    ++total;
    NmeaParser q;
    if (feedAll(q, bad) == NmeaSentence::BadChecksum) ++rejected;
  }
  CHECK(total > 50);
  CHECK(rejected == total);
  // Garbage, truncation and overlong lines never crash and never yield a fix.
  std::mt19937 rng(7);
  NmeaParser g;
  for (int i = 0; i < 200000; ++i) g.feed(static_cast<char>(rng() & 0xFF));
  NmeaParser t;
  CHECK(feedAll(t, good.substr(0, good.size() / 2) + "\r\n") == NmeaSentence::BadChecksum);
  CHECK(!t.fix().ggaValid);
  NmeaParser o;
  CHECK(feedAll(o, "$" + std::string(300, 'A') + "\r\n") == NmeaSentence::None);
  // No-fix GGA is parsed but not valid.
  NmeaParser z;
  CHECK(feedAll(z, withChecksum("GNGGA,000001.00,,,,,0,00,99.0,,M,,M,,")) == NmeaSentence::Gga);
  CHECK(!z.fix().ggaValid);
}

TEST(mmwave_roundtrip_and_resync) {
  MmwavePoint pts[5] = {{2.0f, 0.5f, 0.1f, -0.2f}, {4.5f, -1.0f, 0.0f, 0.0f}, {0.6f, 0.0f, 0.3f, 0.1f},
                        {7.9f, 2.2f, -0.1f, 0.4f}, {3.3f, 0.0f, 0.0f, -1.0f}};
  uint8_t frame[512];
  const size_t n = mmwaveEncode(pts, 5, 1234, frame, sizeof frame);
  CHECK(n == 40 + 8 + 5 * 16);
  MmwaveParser p;
  // Leading garbage including partial magic sequences.
  const uint8_t junk[] = {0x02, 0x01, 0x04, 0x00, 0x02, 0x02, 0x01, 0xFF, 0x13};
  bool got = false;
  for (uint8_t b : junk) got |= p.feed(b);
  CHECK(!got);
  for (size_t i = 0; i < n; ++i) got = p.feed(frame[i]);
  CHECK(got);
  CHECK(p.count() == 5);
  CHECK(p.frameNumber() == 1234);
  for (int i = 0; i < 5; ++i) {
    CHECK_NEAR(p.points()[i].x, pts[i].x, 1e-6);
    CHECK_NEAR(p.points()[i].y, pts[i].y, 1e-6);
    CHECK_NEAR(p.points()[i].doppler, pts[i].doppler, 1e-6);
  }
  // Two frames back to back, then a corrupted length field.
  int frames = 0;
  for (int k = 0; k < 2; ++k)
    for (size_t i = 0; i < n; ++i) frames += p.feed(frame[i]);
  CHECK(frames == 2);
  uint8_t bad[512];
  std::memcpy(bad, frame, n);
  bad[12] = 0xFF;
  bad[13] = 0xFF;  // totalPacketLen > max
  const uint32_t e0 = p.errors();
  for (size_t i = 0; i < n; ++i) p.feed(bad[i]);
  CHECK(p.errors() == e0 + 1);
  // TLV length inconsistent with object count -> rejected.
  std::memcpy(bad, frame, n);
  bad[28] = 6;
  const uint32_t e1 = p.errors();
  bool ok = false;
  for (size_t i = 0; i < n; ++i) ok |= p.feed(bad[i]);
  CHECK(!ok && p.errors() == e1 + 1);
  // Random bytes never crash.
  std::mt19937 rng(3);
  for (int i = 0; i < 500000; ++i) p.feed(static_cast<uint8_t>(rng()));
  for (size_t i = 0; i < n; ++i) got = p.feed(frame[i]);
  CHECK(got && p.count() == 5);
}

RUN_TESTS()
