#include "furrow/mmwave.hpp"

#include <cstring>

namespace furrow {
namespace {
const uint8_t kMagic[8] = {0x02, 0x01, 0x04, 0x03, 0x06, 0x05, 0x08, 0x07};
uint32_t rd32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
void wr32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}
}  // namespace

bool MmwaveParser::feed(uint8_t b) {
  if (sync_ < 8) {
    if (b == kMagic[sync_]) {
      buf_[sync_++] = b;
    } else {
      sync_ = (b == kMagic[0]) ? 1 : 0;
      if (sync_) buf_[0] = b;
    }
    len_ = sync_;
    need_ = 0;
    return false;
  }
  buf_[len_++] = b;
  if (len_ == 16) {
    need_ = rd32(buf_ + 12);  // totalPacketLen
    if (need_ < 40 || need_ > kMaxFrame) {
      ++errors_;
      sync_ = 0;
      len_ = 0;
      return false;
    }
  }
  if (need_ && len_ == need_) {
    sync_ = 0;
    const bool ok = decode();
    len_ = 0;
    if (!ok) ++errors_;
    return ok;
  }
  return false;
}

bool MmwaveParser::decode() {
  // Header after magic: version, totalPacketLen, platform, frameNumber, timeCpuCycles,
  // numDetectedObj, numTLVs, subFrameNumber (8 x u32).
  frame_ = rd32(buf_ + 20);
  const uint32_t numObj = rd32(buf_ + 28);
  const uint32_t numTlv = rd32(buf_ + 32);
  size_t off = 40;
  n_ = 0;
  for (uint32_t t = 0; t < numTlv; ++t) {
    if (off + 8 > len_) return false;
    const uint32_t type = rd32(buf_ + off), length = rd32(buf_ + off + 4);
    off += 8;
    if (off + length > len_) return false;
    if (type == 1) {
      if (length != numObj * 16) return false;
      for (uint32_t i = 0; i < numObj && n_ < kMaxPoints; ++i) {
        float v[4];
        std::memcpy(v, buf_ + off + 16 * i, 16);
        // TI frame: x right, y forward, z up  ->  ours: x forward, y left.
        pts_[n_++] = {v[1], -v[0], v[2], v[3]};
      }
    }
    off += length;
  }
  return true;
}

size_t mmwaveEncode(const MmwavePoint* pts, int n, uint32_t frameNumber, uint8_t* out, size_t cap) {
  const size_t total = 40 + 8 + size_t(n) * 16;
  if (cap < total) return 0;
  std::memcpy(out, kMagic, 8);
  wr32(out + 8, 0x03050004);
  wr32(out + 12, static_cast<uint32_t>(total));
  wr32(out + 16, 0xA6843);
  wr32(out + 20, frameNumber);
  wr32(out + 24, 0);
  wr32(out + 28, static_cast<uint32_t>(n));
  wr32(out + 32, 1);
  wr32(out + 36, 0);
  wr32(out + 40, 1);
  wr32(out + 44, static_cast<uint32_t>(n * 16));
  for (int i = 0; i < n; ++i) {
    const float v[4] = {-pts[i].y, pts[i].x, pts[i].z, pts[i].doppler};
    std::memcpy(out + 48 + 16 * i, v, 16);
  }
  return total;
}

}  // namespace furrow
