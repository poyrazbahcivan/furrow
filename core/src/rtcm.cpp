#include "furrow/rtcm.hpp"

#include <cstring>

extern "C" {
#include "furrow_protocol.h"  // fp_siphash24
}

namespace furrow::rtcm {
namespace {
void put32(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = uint8_t(v >> (8 * i)); }
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void put64(uint8_t* p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = uint8_t(v >> (8 * i)); }
uint64_t get64(const uint8_t* p) { uint64_t v = 0; for (int i = 7; i >= 0; --i) v = v << 8 | p[i]; return v; }
bool ctEqual(uint64_t a, uint64_t b) { return (a ^ b) == 0; }
}  // namespace

uint32_t crc24q(const uint8_t* p, size_t n) {
  uint32_t crc = 0;
  for (size_t i = 0; i < n; ++i) {
    crc ^= uint32_t(p[i]) << 16;
    for (int k = 0; k < 8; ++k) {
      crc <<= 1;
      if (crc & 0x1000000u) crc ^= 0x1864CFBu;
    }
  }
  return crc & 0xFFFFFFu;
}

bool Framer::push(uint8_t b) {
  if (need_ != 0 && have_ == need_) { have_ = 0; need_ = 0; }  // previous frame consumed
  if (have_ == 0 && b != 0xD3) return false;
  buf_[have_++] = b;
  if (have_ == 2 && (b & 0xFC) != 0) { have_ = 0; return false; }  // reserved bits must be zero
  if (have_ == 3) need_ = 3 + ((size_t(buf_[1] & 0x03) << 8) | buf_[2]) + 3;
  if (need_ == 0 || have_ < need_) return false;
  const uint32_t want = uint32_t(buf_[need_ - 3]) << 16 | uint32_t(buf_[need_ - 2]) << 8 | buf_[need_ - 1];
  if (crc24q(buf_, need_ - 3) == want) return true;
  // Bad CRC: resynchronise on the next preamble inside what we buffered.
  ++crcErrors_;
  size_t s = 1;
  while (s < have_ && buf_[s] != 0xD3) ++s;
  const size_t rest = have_ - s;
  have_ = 0; need_ = 0;
  uint8_t tmp[kMaxFrame];
  std::memcpy(tmp, buf_ + s, rest);
  bool done = false;
  for (size_t i = 0; i < rest; ++i) done = push(tmp[i]);
  return done;
}

uint16_t Framer::messageType() const {
  if (have_ < 5) return 0;
  return uint16_t((uint16_t(buf_[3]) << 4) | (buf_[4] >> 4));
}

size_t fragment(const uint8_t* msg, size_t len, uint32_t session, uint32_t counter, const uint8_t key[16],
                Packet* out, size_t maxOut) {
  if (len == 0 || len > kMaxFrame) return 0;
  const size_t count = (len + kDataMax - 1) / kDataMax;
  if (count > maxOut) return 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t* p = out[i].data;
    const size_t off = i * kDataMax, n = (len - off < kDataMax) ? len - off : kDataMax;
    p[0] = 'F'; p[1] = 'C';
    put32(p + 2, session);
    put32(p + 6, counter);
    p[10] = uint8_t(i); p[11] = uint8_t(count);
    p[12] = uint8_t(len); p[13] = uint8_t(len >> 8);
    std::memcpy(p + kHeader, msg + off, n);
    put64(p + kHeader + n, fp_siphash24(key, p, kHeader + n));
    out[i].size = kHeader + n + kTag;
  }
  return count;
}

Reassembler::Result Reassembler::accept(const uint8_t* p, size_t n, const uint8_t key[16]) {
  if (n < kHeader + 1 + kTag || n > kPacketMax || p[0] != 'F' || p[1] != 'C') return Result::Malformed;
  if (!ctEqual(fp_siphash24(key, p, n - kTag), get64(p + n - kTag))) return Result::BadTag;
  const uint32_t session = get32(p + 2), counter = get32(p + 6);
  const uint8_t idx = p[10], count = p[11];
  const size_t len = size_t(p[12]) | size_t(p[13]) << 8;
  const size_t dataN = n - kHeader - kTag;
  if (count == 0 || count > kMaxFragments || idx >= count || len == 0 || len > kMaxFrame) return Result::Malformed;
  if ((len + kDataMax - 1) / kDataMax != count) return Result::Malformed;
  const size_t off = size_t(idx) * kDataMax;
  const size_t want = (len - off < kDataMax) ? len - off : kDataMax;
  if (dataN != want) return Result::Malformed;

  if (!haveSession_ || session != session_) {  // first packet, or the base rebooted
    haveSession_ = true; session_ = session; lastDone_ = 0; inProgress_ = false;
  } else if (counter <= lastDone_) {
    return Result::Replay;
  }
  if (!inProgress_ || counter != current_) {   // a newer message starts; drop any partial one
    if (inProgress_ && counter < current_) return Result::Replay;
    inProgress_ = true; current_ = counter; count_ = count; len_ = len;
    std::memset(gotMask_, 0, sizeof gotMask_);
  }
  if (count != count_ || len != len_) return Result::Malformed;
  std::memcpy(msg_ + off, p + kHeader, dataN);
  gotMask_[idx] = 1;
  for (uint8_t i = 0; i < count_; ++i)
    if (!gotMask_[i]) return Result::Partial;
  inProgress_ = false;
  lastDone_ = counter;
  // The reassembled frame must itself be valid RTCM 3.
  if (len_ < 6 || msg_[0] != 0xD3) return Result::BadCrc;
  const uint32_t want24 = uint32_t(msg_[len_ - 3]) << 16 | uint32_t(msg_[len_ - 2]) << 8 | msg_[len_ - 1];
  if (crc24q(msg_, len_ - 3) != want24) return Result::BadCrc;
  return Result::Complete;
}

}  // namespace furrow::rtcm
