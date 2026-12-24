#pragma once
// RTCM 3 corrections: framing (CRC-24Q) and an authenticated, fragmented broadcast link sized for
// ESP-NOW (250-byte payloads) from the Furrow base station to the kit.
//
// Packet: 'F' 'C' | session u32 | counter u32 | index u8 | count u8 | msgLen u16 | data | SipHash-2-4 tag (8)
// All integers little-endian. The tag covers everything before it, under the 128-bit key paired
// between base and kit. A counter at or below the last one seen in the same session is rejected
// (replay); a new session (base reboot) is accepted, and stale corrections from an old session are
// then rejected by the receiver's own correction-age limit.
#include <cstddef>
#include <cstdint>

namespace furrow::rtcm {

constexpr size_t kMaxFrame = 3 + 1023 + 3;
constexpr size_t kPacketMax = 250;
constexpr size_t kHeader = 14, kTag = 8;
constexpr size_t kDataMax = kPacketMax - kHeader - kTag;  // 228
constexpr size_t kMaxFragments = (kMaxFrame + kDataMax - 1) / kDataMax;

uint32_t crc24q(const uint8_t* p, size_t n);

/// Streaming RTCM 3 framer: feed bytes, get whole frames with a valid CRC.
class Framer {
 public:
  /// Returns true when `b` completes a valid frame (available via frame()/size()).
  bool push(uint8_t b);
  const uint8_t* frame() const { return buf_; }
  size_t size() const { return have_; }
  uint16_t messageType() const;
  uint32_t crcErrors() const { return crcErrors_; }

 private:
  uint8_t buf_[kMaxFrame] = {};
  size_t have_ = 0, need_ = 0;
  uint32_t crcErrors_ = 0;
};

struct Packet {
  uint8_t data[kPacketMax];
  size_t size = 0;
};

/// Split one RTCM frame into signed packets. Returns the packet count (0 if it does not fit).
size_t fragment(const uint8_t* msg, size_t len, uint32_t session, uint32_t counter, const uint8_t key[16],
                Packet* out, size_t maxOut);

/// Rebuilds frames from packets; rejects bad tags, replays, and frames with a bad CRC.
class Reassembler {
 public:
  enum class Result { Partial, Complete, BadTag, Replay, Malformed, BadCrc };
  Result accept(const uint8_t* p, size_t n, const uint8_t key[16]);
  const uint8_t* message() const { return msg_; }
  size_t size() const { return len_; }

 private:
  uint8_t msg_[kMaxFrame] = {};
  size_t len_ = 0;
  bool haveSession_ = false;
  uint32_t session_ = 0, lastDone_ = 0, current_ = 0;
  bool inProgress_ = false;
  uint8_t count_ = 0, gotMask_[kMaxFragments] = {};
};

}  // namespace furrow::rtcm
