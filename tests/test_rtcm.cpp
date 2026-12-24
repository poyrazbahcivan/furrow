// RTCM 3 framing and the signed base-to-kit correction link.
#include <cstring>
#include <random>
#include <vector>

#include "check.hpp"
#include "furrow/rtcm.hpp"

using namespace furrow::rtcm;

static const uint8_t kKey[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

// A published RTCM 1005 example frame (station reference point); last 3 bytes are its CRC-24Q.
static const uint8_t k1005[] = {0xD3, 0x00, 0x13, 0x3E, 0xD7, 0xD3, 0x02, 0x02, 0x98, 0x0E, 0xDE, 0xEF, 0x34,
                                0xB4, 0xBD, 0x62, 0xAC, 0x09, 0x41, 0x98, 0x6F, 0x33, 0x36, 0x0B, 0x98};

static std::vector<uint8_t> makeFrame(uint16_t type, size_t payload, uint32_t seed) {
  std::vector<uint8_t> f(3 + payload + 3);
  f[0] = 0xD3; f[1] = uint8_t(payload >> 8); f[2] = uint8_t(payload);
  std::mt19937 rng(seed);
  for (size_t i = 3; i < 3 + payload; ++i) f[i] = uint8_t(rng());
  f[3] = uint8_t(type >> 4); f[4] = uint8_t((type & 15) << 4) | (f[4] & 15);
  const uint32_t c = crc24q(f.data(), 3 + payload);
  f[3 + payload] = uint8_t(c >> 16); f[4 + payload] = uint8_t(c >> 8); f[5 + payload] = uint8_t(c);
  return f;
}

TEST(crc24q_matches_published_1005_frame) {
  CHECK(crc24q(k1005, sizeof k1005 - 3) == 0x360B98u);
}

TEST(framer_finds_frames_in_noise_and_resyncs_after_corruption) {
  Framer fr;
  std::vector<uint8_t> stream = {0x00, 0xD3, 0xFF, 0x12};       // junk, a false preamble
  auto a = makeFrame(1074, 400, 1), b = makeFrame(1124, 300, 2), bad = makeFrame(1094, 200, 3);
  bad[50] ^= 0x40;                                             // corrupt one
  for (auto* v : {&a, &bad, &b}) stream.insert(stream.end(), v->begin(), v->end());
  std::vector<uint16_t> types;
  for (uint8_t x : stream)
    if (fr.push(x)) types.push_back(fr.messageType());
  CHECK(types.size() == 2);
  CHECK(types.size() == 2 && types[0] == 1074 && types[1] == 1124);
  CHECK(fr.crcErrors() >= 1);
  Framer f2;
  bool got = false;
  for (uint8_t x : k1005) got = f2.push(x);
  CHECK(got && f2.messageType() == 1005);
}

TEST(fragment_and_reassemble_round_trip) {
  for (size_t payload : {10u, 200u, 228u, 600u, 1023u}) {
    auto f = makeFrame(1077, payload, uint32_t(payload));
    Packet pk[kMaxFragments];
    const size_t n = fragment(f.data(), f.size(), 0xABCD, 7, kKey, pk, kMaxFragments);
    CHECK(n == (f.size() + kDataMax - 1) / kDataMax);
    Reassembler r;
    Reassembler::Result res = Reassembler::Result::Malformed;
    for (size_t i = n; i-- > 0;) {                              // out of order on purpose
      CHECK(pk[i].size <= kPacketMax);
      res = r.accept(pk[i].data, pk[i].size, kKey);
    }
    CHECK(res == Reassembler::Result::Complete);
    CHECK(r.size() == f.size() && std::memcmp(r.message(), f.data(), f.size()) == 0);
  }
}

TEST(rejects_forgery_replay_and_wrong_key) {
  auto f = makeFrame(1005, 19, 9);
  Packet pk[kMaxFragments];
  fragment(f.data(), f.size(), 1, 10, kKey, pk, kMaxFragments);
  Reassembler r;
  CHECK(r.accept(pk[0].data, pk[0].size, kKey) == Reassembler::Result::Complete);
  CHECK(r.accept(pk[0].data, pk[0].size, kKey) == Reassembler::Result::Replay);  // same counter again
  Packet t = pk[0];
  t.data[kHeader + 4] ^= 1;                                     // tamper with the data
  CHECK(r.accept(t.data, t.size, kKey) == Reassembler::Result::BadTag);
  uint8_t other[16] = {};
  Packet o[kMaxFragments];
  fragment(f.data(), f.size(), 1, 11, other, o, kMaxFragments);
  CHECK(r.accept(o[0].data, o[0].size, kKey) == Reassembler::Result::BadTag);
  Packet older[kMaxFragments];
  fragment(f.data(), f.size(), 1, 9, kKey, older, kMaxFragments);   // older counter
  CHECK(r.accept(older[0].data, older[0].size, kKey) == Reassembler::Result::Replay);
  Packet reboot[kMaxFragments];
  fragment(f.data(), f.size(), 2, 1, kKey, reboot, kMaxFragments);  // base rebooted: new session
  CHECK(r.accept(reboot[0].data, reboot[0].size, kKey) == Reassembler::Result::Complete);
}

TEST(lost_fragment_drops_message_and_next_one_completes) {
  auto a = makeFrame(1074, 700, 4), b = makeFrame(1084, 500, 5);
  Packet pa[kMaxFragments], pb[kMaxFragments];
  const size_t na = fragment(a.data(), a.size(), 3, 1, kKey, pa, kMaxFragments);
  const size_t nb = fragment(b.data(), b.size(), 3, 2, kKey, pb, kMaxFragments);
  Reassembler r;
  for (size_t i = 0; i + 1 < na; ++i) CHECK(r.accept(pa[i].data, pa[i].size, kKey) == Reassembler::Result::Partial);
  Reassembler::Result res = Reassembler::Result::Malformed;
  for (size_t i = 0; i < nb; ++i) res = r.accept(pb[i].data, pb[i].size, kKey);
  CHECK(res == Reassembler::Result::Complete);
  CHECK(r.size() == b.size() && std::memcmp(r.message(), b.data(), b.size()) == 0);
  CHECK(r.accept(pa[na - 1].data, pa[na - 1].size, kKey) == Reassembler::Result::Replay);  // late piece of the old one
}

TEST(malformed_packets_are_rejected) {
  Reassembler r;
  uint8_t junk[40] = {'F', 'C'};
  CHECK(r.accept(junk, sizeof junk, kKey) == Reassembler::Result::BadTag);
  CHECK(r.accept(junk, 5, kKey) == Reassembler::Result::Malformed);
  auto f = makeFrame(1005, 19, 9);
  Packet pk[kMaxFragments];
  CHECK(fragment(f.data(), f.size(), 1, 1, kKey, pk, 0) == 0);  // no room
}

RUN_TESTS()
