#include "furrow_protocol.h"

#include <string.h>

uint16_t fp_crc16(const uint8_t* d, size_t n) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < n; ++i) {
    crc ^= (uint16_t)d[i] << 8;
    for (int b = 0; b < 8; ++b) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

size_t fp_cobs_encode(const uint8_t* in, size_t len, uint8_t* out) {
  size_t read = 0, write = 1, code_idx = 0;
  uint8_t code = 1;
  while (read < len) {
    if (in[read] == 0) {
      out[code_idx] = code;
      code = 1;
      code_idx = write++;
      read++;
    } else {
      out[write++] = in[read++];
      if (++code == 0xFF) {
        out[code_idx] = code;
        code = 1;
        code_idx = write++;
      }
    }
  }
  out[code_idx] = code;
  return write;
}

size_t fp_cobs_decode(const uint8_t* in, size_t len, uint8_t* out) {
  size_t read = 0, write = 0;
  while (read < len) {
    const uint8_t code = in[read];
    if (code == 0 || read + code > len) return 0; /* block = code byte + (code-1) data bytes */
    read++;
    for (uint8_t i = 1; i < code; ++i) {
      if (read >= len) return 0;
      if (in[read] == 0) return 0;
      out[write++] = in[read++];
    }
    if (code != 0xFF && read != len) out[write++] = 0;
  }
  return write;
}

/* ---- SipHash-2-4 (Aumasson & Bernstein), reference structure ---- */
#define ROTL(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define SIPROUND                                                     \
  do {                                                               \
    v0 += v1; v1 = ROTL(v1, 13); v1 ^= v0; v0 = ROTL(v0, 32);         \
    v2 += v3; v3 = ROTL(v3, 16); v3 ^= v2;                           \
    v0 += v3; v3 = ROTL(v3, 21); v3 ^= v0;                           \
    v2 += v1; v1 = ROTL(v1, 17); v1 ^= v2; v2 = ROTL(v2, 32);         \
  } while (0)

static uint64_t le64(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
  return v;
}

uint64_t fp_siphash24(const uint8_t key[16], const uint8_t* in, size_t inlen) {
  const uint64_t k0 = le64(key), k1 = le64(key + 8);
  uint64_t v0 = 0x736f6d6570736575ULL ^ k0;
  uint64_t v1 = 0x646f72616e646f6dULL ^ k1;
  uint64_t v2 = 0x6c7967656e657261ULL ^ k0;
  uint64_t v3 = 0x7465646279746573ULL ^ k1;
  const size_t end = inlen - (inlen % 8);
  for (size_t i = 0; i < end; i += 8) {
    const uint64_t m = le64(in + i);
    v3 ^= m;
    SIPROUND;
    SIPROUND;
    v0 ^= m;
  }
  uint64_t b = ((uint64_t)inlen) << 56;
  const size_t left = inlen & 7;
  for (size_t i = 0; i < left; ++i) b |= ((uint64_t)in[end + i]) << (8 * i);
  v3 ^= b;
  SIPROUND;
  SIPROUND;
  v0 ^= b;
  v2 ^= 0xff;
  SIPROUND;
  SIPROUND;
  SIPROUND;
  SIPROUND;
  return v0 ^ v1 ^ v2 ^ v3;
}

/* ---- Little-endian helpers ---- */
static void put16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void put64(uint8_t* p, uint64_t v) { for (int i = 0; i < 8; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static uint16_t get16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t get32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static size_t frame(uint8_t type, const uint8_t* payload, size_t n, uint8_t* out) {
  uint8_t raw[FP_MAX_PAYLOAD + 3];
  raw[0] = type;
  memcpy(raw + 1, payload, n);
  put16(raw + 1 + n, fp_crc16(raw, 1 + n));
  const size_t len = fp_cobs_encode(raw, n + 3, out);
  out[len] = 0;
  return len + 1;
}

size_t fp_encode_app(const fp_app_msg_t* m, uint8_t* out) {
  uint8_t p[4];
  put16(p, m->seq);
  p[2] = (uint8_t)((m->req_motion ? 1 : 0) | (m->req_blades ? 2 : 0) | (m->req_stop ? 4 : 0));
  p[3] = m->app_mode;
  return frame(FP_MSG_APP_TO_SAFETY, p, sizeof p, out);
}

size_t fp_encode_safety(const fp_safety_msg_t* m, uint8_t* out) {
  uint8_t p[12];
  put16(p, m->seq);
  p[2] = m->state;
  put16(p + 3, m->causes);
  p[5] = m->outputs;
  put16(p + 6, m->supply_mv);
  put16(p + 8, (uint16_t)m->tilt_cdeg);
  put16(p + 10, m->remote_age_ms);
  return frame(FP_MSG_SAFETY_TO_APP, p, sizeof p, out);
}

#define FP_REMOTE_BODY 10
size_t fp_encode_remote(const fp_remote_msg_t* m, const uint8_t key[16], uint8_t* out) {
  uint8_t p[FP_REMOTE_BODY + 8];
  put32(p, m->remote_id);
  put32(p + 4, m->counter);
  p[8] = (uint8_t)((m->estop ? 1 : 0) | (m->arm ? 2 : 0) | (m->deadman ? 4 : 0) | (m->pause ? 8 : 0) |
                   (m->resume ? 16 : 0));
  p[9] = m->battery_pct;
  put64(p + FP_REMOTE_BODY, fp_siphash24(key, p, FP_REMOTE_BODY));
  return frame(FP_MSG_REMOTE, p, sizeof p, out);
}

uint8_t fp_decode(const uint8_t* f, size_t len, uint8_t* payload, size_t* plen) {
  uint8_t raw[FP_MAX_PAYLOAD + 3];
  if (len == 0 || len > FP_MAX_FRAME) return 0;
  const size_t n = fp_cobs_decode(f, len, raw);
  if (n < 3 || n > sizeof raw) return 0;
  if (fp_crc16(raw, n - 2) != get16(raw + n - 2)) return 0;
  memcpy(payload, raw + 1, n - 3);
  *plen = n - 3;
  return raw[0];
}

bool fp_parse_app(const uint8_t* p, size_t n, fp_app_msg_t* m) {
  if (n != 4) return false;
  m->seq = get16(p);
  m->req_motion = p[2] & 1;
  m->req_blades = (p[2] & 2) != 0;
  m->req_stop = (p[2] & 4) != 0;
  m->app_mode = p[3];
  return true;
}

bool fp_parse_safety(const uint8_t* p, size_t n, fp_safety_msg_t* m) {
  if (n != 12) return false;
  m->seq = get16(p);
  m->state = p[2];
  m->causes = get16(p + 3);
  m->outputs = p[5];
  m->supply_mv = get16(p + 6);
  m->tilt_cdeg = (int16_t)get16(p + 8);
  m->remote_age_ms = get16(p + 10);
  return true;
}

bool fp_parse_remote(const uint8_t* p, size_t n, const uint8_t key[16], uint32_t* last, fp_remote_msg_t* m) {
  if (n != FP_REMOTE_BODY + 8) return false;
  const uint64_t tag = fp_siphash24(key, p, FP_REMOTE_BODY);
  uint64_t got = 0;
  for (int i = 7; i >= 0; --i) got = (got << 8) | p[FP_REMOTE_BODY + i];
  /* Constant-time compare. */
  uint64_t diff = tag ^ got;
  if (diff != 0) return false;
  const uint32_t ctr = get32(p + 4);
  if (ctr <= *last) return false; /* replay or reordering */
  *last = ctr;
  m->remote_id = get32(p);
  m->counter = ctr;
  m->estop = p[8] & 1;
  m->arm = (p[8] & 2) != 0;
  m->deadman = (p[8] & 4) != 0;
  m->pause = (p[8] & 8) != 0;
  m->resume = (p[8] & 16) != 0;
  m->battery_pct = p[9];
  return true;
}

void fp_rx_init(fp_rx_t* rx) {
  rx->len = 0;
  rx->overflow = false;
}

uint8_t fp_rx_byte(fp_rx_t* rx, uint8_t b, uint8_t* payload, size_t* plen) {
  if (b == 0) {
    uint8_t t = 0;
    if (!rx->overflow && rx->len > 0) t = fp_decode(rx->buf, rx->len, payload, plen);
    rx->len = 0;
    rx->overflow = false;
    return t;
  }
  if (rx->len < sizeof rx->buf) rx->buf[rx->len++] = b;
  else rx->overflow = true;
  return 0;
}
