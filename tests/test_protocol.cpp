#include "check.hpp"
#include <cstring>
#include <random>
extern "C" {
#include "furrow_protocol.h"
}

TEST(siphash_reference_vector) {
  uint8_t key[16], msg[15];
  for (int i = 0; i < 16; ++i) key[i] = uint8_t(i);
  for (int i = 0; i < 15; ++i) msg[i] = uint8_t(i);
  CHECK(fp_siphash24(key, msg, 15) == 0xa129ca6149be45e5ULL);  // Aumasson & Bernstein, appendix A
}

TEST(cobs_roundtrip_random) {
  std::mt19937 rng(1);
  for (int k = 0; k < 2000; ++k) {
    uint8_t in[300], enc[310], dec[310];
    const size_t n = rng() % 300;
    for (size_t i = 0; i < n; ++i) in[i] = (rng() % 4 == 0) ? 0 : uint8_t(rng());
    const size_t e = fp_cobs_encode(in, n, enc);
    for (size_t i = 0; i < e; ++i) CHECK(enc[i] != 0);
    const size_t d = fp_cobs_decode(enc, e, dec);
    CHECK(d == n);
    CHECK(std::memcmp(in, dec, n) == 0);
  }
}

TEST(app_and_safety_roundtrip) {
  fp_app_msg_t a{513, true, false, true, 3};
  uint8_t f[FP_MAX_FRAME], p[FP_MAX_PAYLOAD];
  size_t n = fp_encode_app(&a, f), pl;
  CHECK(f[n - 1] == 0);
  CHECK(fp_decode(f, n - 1, p, &pl) == FP_MSG_APP_TO_SAFETY);
  fp_app_msg_t b{};
  CHECK(fp_parse_app(p, pl, &b));
  CHECK(b.seq == 513 && b.req_motion && !b.req_blades && b.req_stop && b.app_mode == 3);
  fp_safety_msg_t s{7, 2, 0x1234, 0x1b, 12600, -345, 42};
  n = fp_encode_safety(&s, f);
  CHECK(fp_decode(f, n - 1, p, &pl) == FP_MSG_SAFETY_TO_APP);
  fp_safety_msg_t t{};
  CHECK(fp_parse_safety(p, pl, &t));
  CHECK(t.causes == 0x1234 && t.tilt_cdeg == -345 && t.supply_mv == 12600 && t.remote_age_ms == 42);
}

TEST(every_single_bit_flip_detected) {
  fp_safety_msg_t s{7, 2, 0x1234, 0x1b, 12600, -345, 42};
  uint8_t f[FP_MAX_FRAME], p[FP_MAX_PAYLOAD];
  const size_t n = fp_encode_safety(&s, f);
  int undetected = 0;
  for (size_t i = 0; i + 1 < n; ++i)
    for (int b = 0; b < 8; ++b) {
      uint8_t g[FP_MAX_FRAME];
      std::memcpy(g, f, n);
      g[i] ^= uint8_t(1u << b);
      size_t pl;
      if (g[i] != 0 && fp_decode(g, n - 1, p, &pl) == FP_MSG_SAFETY_TO_APP) ++undetected;
    }
  CHECK(undetected == 0);
}

TEST(remote_auth_and_replay) {
  uint8_t key[16];
  for (int i = 0; i < 16; ++i) key[i] = uint8_t(0xA0 + i);
  fp_remote_msg_t m{0xCAFE01, 100, false, true, true, false, false, 87};
  uint8_t f[FP_MAX_FRAME], p[FP_MAX_PAYLOAD];
  size_t n = fp_encode_remote(&m, key, f), pl;
  CHECK(fp_decode(f, n - 1, p, &pl) == FP_MSG_REMOTE);
  uint32_t last = 99;
  fp_remote_msg_t r{};
  CHECK(fp_parse_remote(p, pl, key, &last, &r));
  CHECK(r.arm && r.deadman && !r.estop && r.battery_pct == 87 && last == 100);
  CHECK(!fp_parse_remote(p, pl, key, &last, &r));  // replay rejected
  uint8_t wrong[16] = {0};
  last = 0;
  CHECK(!fp_parse_remote(p, pl, wrong, &last, &r));  // wrong key
  p[8] ^= 1;  // attacker flips the e-stop bit
  last = 0;
  CHECK(!fp_parse_remote(p, pl, key, &last, &r));
}

TEST(stream_receiver_resyncs) {
  fp_app_msg_t a{1, true, true, false, 2};
  uint8_t f[FP_MAX_FRAME], p[FP_MAX_PAYLOAD];
  const size_t n = fp_encode_app(&a, f);
  fp_rx_t rx;
  fp_rx_init(&rx);
  size_t pl;
  int got = 0;
  const uint8_t junk[] = {0x55, 0x13, 0x00, 0x99, 0x00};  // line noise, then a delimiter
  for (uint8_t b : junk) got += fp_rx_byte(&rx, b, p, &pl) != 0;
  for (size_t i = 0; i < n; ++i) got += fp_rx_byte(&rx, f[i], p, &pl) == FP_MSG_APP_TO_SAFETY;
  CHECK(got == 1);
}
RUN_TESTS()
