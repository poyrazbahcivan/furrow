// Parser for the TI mmWave SDK UART output (IWR6843AOP out-of-box demo, SDK 3.x):
// frame = magic(8) + header(32) + TLVs; TLV type 1 = detected points {x, y, z, doppler} float32.
// Converts points to range/bearing in the radar frame (x forward, y left). Pure, host-tested.
#pragma once
#include <cstddef>
#include <cstdint>

namespace furrow {

struct MmwavePoint {
  float x, y, z, doppler;  // m, m, m, m/s (radar frame after axis remap)
};

class MmwaveParser {
 public:
  static constexpr size_t kMaxFrame = 2048;
  static constexpr int kMaxPoints = 64;
  // Feed bytes; returns true when a complete, well-formed frame was decoded.
  bool feed(uint8_t b);
  int count() const { return n_; }
  const MmwavePoint* points() const { return pts_; }
  uint32_t frameNumber() const { return frame_; }
  uint32_t errors() const { return errors_; }

 private:
  bool decode();
  uint8_t buf_[kMaxFrame];
  size_t len_ = 0, need_ = 0;
  int sync_ = 0;
  MmwavePoint pts_[kMaxPoints];
  int n_ = 0;
  uint32_t frame_ = 0, errors_ = 0;
};

// Encoder used by tests and the simulator's radar replay.
size_t mmwaveEncode(const MmwavePoint* pts, int n, uint32_t frameNumber, uint8_t* out, size_t cap);

}  // namespace furrow
