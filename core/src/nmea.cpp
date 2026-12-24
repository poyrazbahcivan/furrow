#include "furrow/nmea.hpp"

#include <cstdlib>
#include <cstring>

namespace furrow {
namespace {

int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Splits a sentence body in place on ',' (the '*' checksum is already cut off).
int split(char* s, char** fields, int maxFields) {
  int n = 0;
  fields[n++] = s;
  for (char* p = s; *p && n < maxFields; ++p)
    if (*p == ',') {
      *p = 0;
      fields[n++] = p + 1;
    }
  return n;
}

double num(const char* f, double dflt = 0) { return (f && *f) ? std::strtod(f, nullptr) : dflt; }

bool typeIs(const char* talkerType, const char* type) {
  // talkerType is e.g. "GNGGA" / "GPGGA" / "GNHDT"; compare the last 3 chars.
  const size_t n = std::strlen(talkerType);
  return n >= 5 && std::strcmp(talkerType + n - 3, type) == 0;
}

}  // namespace

bool nmeaChecksumOk(const char* s, size_t n) {
  if (n < 4 || s[0] != '$') return false;
  const char* star = static_cast<const char*>(std::memchr(s, '*', n));
  if (!star || static_cast<size_t>(star - s) + 3 > n) return false;
  uint8_t c = 0;
  for (const char* p = s + 1; p < star; ++p) c ^= static_cast<uint8_t>(*p);
  const int hi = hexVal(star[1]), lo = hexVal(star[2]);
  return hi >= 0 && lo >= 0 && c == ((hi << 4) | lo);
}

double nmeaToDegrees(const char* f, char hemi) {
  if (!f || !*f) return 0;
  const double v = std::strtod(f, nullptr);
  const double deg = static_cast<int>(v / 100);
  const double d = deg + (v - deg * 100) / 60.0;
  return (hemi == 'S' || hemi == 'W') ? -d : d;
}

NmeaSentence NmeaParser::feed(char c) {
  if (c == '$') {
    inSentence_ = true;
    len_ = 0;
    buf_[len_++] = c;
    return NmeaSentence::None;
  }
  if (!inSentence_) return NmeaSentence::None;
  if (c == '\r' || c == '\n') {
    inSentence_ = false;
    return finish();
  }
  if (len_ + 1 >= sizeof(buf_)) {  // overlong: drop
    inSentence_ = false;
    return NmeaSentence::None;
  }
  buf_[len_++] = c;
  return NmeaSentence::None;
}

NmeaSentence NmeaParser::finish() {
  if (!nmeaChecksumOk(buf_, len_)) {
    ++bad_;
    return NmeaSentence::BadChecksum;
  }
  char* star = static_cast<char*>(std::memchr(buf_, '*', len_));
  *star = 0;
  char* f[24];
  const int n = split(buf_ + 1, f, 24);
  if (typeIs(f[0], "GGA") && n >= 14) {
    // $GNGGA,hhmmss.ss,llll.ll,a,yyyyy.yy,a,q,ss,hdop,alt,M,geoid,M,age,ref
    const double hms = num(f[1]);
    const int hh = static_cast<int>(hms / 10000), mm = static_cast<int>(hms / 100) % 100;
    fix_.utcSeconds = hh * 3600 + mm * 60 + (hms - hh * 10000 - mm * 100);
    fix_.latDeg = nmeaToDegrees(f[2], f[3][0]);
    fix_.lonDeg = nmeaToDegrees(f[4], f[5][0]);
    fix_.quality = static_cast<int>(num(f[6]));
    fix_.satellites = static_cast<int>(num(f[7]));
    fix_.hdop = num(f[8], 99);
    fix_.altM = num(f[9]) + num(f[11]);  // ellipsoidal = MSL + geoid separation
    fix_.ageS = num(f[13], -1);
    fix_.ggaValid = fix_.quality > 0 && *f[2] && *f[4];
    return NmeaSentence::Gga;
  }
  if (typeIs(f[0], "GST") && n >= 9) {
    // $GNGST,hhmmss.ss,rms,smaj,smin,orient,lat_sd,lon_sd,alt_sd
    fix_.sigmaLatM = num(f[6], 99);
    fix_.sigmaLonM = num(f[7], 99);
    fix_.sigmaAltM = num(f[8], 99);
    fix_.gstValid = *f[6] && *f[7];
    return NmeaSentence::Gst;
  }
  if (typeIs(f[0], "HDT") && n >= 2) {
    fix_.headingValid = *f[1] != 0;
    fix_.headingDeg = num(f[1]);
    return NmeaSentence::Hdt;
  }
  if (typeIs(f[0], "THS") && n >= 3) {
    // $GNTHS,heading,mode  (mode A = autonomous/valid, V = invalid)
    fix_.headingValid = *f[1] && f[2][0] == 'A';
    fix_.headingDeg = num(f[1]);
    return NmeaSentence::Ths;
  }
  return NmeaSentence::Other;
}

}  // namespace furrow
