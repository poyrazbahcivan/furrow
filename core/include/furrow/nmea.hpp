// Streaming NMEA 0183 parser for the RTK receiver (Unicore UM982: GGA, GST, HDT/THS).
// Pure, allocation-free, host-tested (tests/test_nmea.cpp). Checksums are mandatory.
#pragma once
#include <cstddef>
#include <cstdint>

namespace furrow {

struct NmeaFix {
  // GGA
  bool ggaValid = false;
  double utcSeconds = 0;  // seconds of day
  double latDeg = 0, lonDeg = 0, altM = 0;
  int quality = 0;        // 0 none, 1 single, 2 DGPS, 4 RTK fixed, 5 RTK float
  int satellites = 0;
  double hdop = 99, ageS = -1;
  // GST
  bool gstValid = false;
  double sigmaLatM = 99, sigmaLonM = 99, sigmaAltM = 99;
  // HDT / THS (dual-antenna heading, degrees true, clockwise from north)
  bool headingValid = false;
  double headingDeg = 0;
};

enum class NmeaSentence : uint8_t { None = 0, Gga, Gst, Hdt, Ths, Other, BadChecksum };

class NmeaParser {
 public:
  // Feed one byte; returns which sentence completed (None while mid-sentence).
  NmeaSentence feed(char c);
  const NmeaFix& fix() const { return fix_; }
  uint32_t badChecksums() const { return bad_; }

 private:
  NmeaSentence finish();
  char buf_[128];
  size_t len_ = 0;
  bool inSentence_ = false;
  NmeaFix fix_;
  uint32_t bad_ = 0;
};

// Helpers exposed for tests.
bool nmeaChecksumOk(const char* s, size_t n);  // s starts at '$', n excludes CR/LF
double nmeaToDegrees(const char* field, char hemisphere);  // ddmm.mmmm / dddmm.mmmm

}  // namespace furrow
