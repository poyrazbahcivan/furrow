/*
 * Furrow wire protocol (shared by ESP32 app firmware, STM32 safety firmware, remote, simulator).
 *
 * Framing: payload -> [type u8][payload][crc16 CCITT-FALSE, LE] -> COBS -> 0x00 delimiter.
 * Remote frames are additionally authenticated with SipHash-2-4 (64-bit tag) under a 128-bit key
 * paired at installation, with a strictly increasing 32-bit counter (replay protection).
 * All integers little-endian. Pure C99, no heap.
 */
#ifndef FURROW_PROTOCOL_H
#define FURROW_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FP_MAX_PAYLOAD 48
#define FP_MAX_FRAME (FP_MAX_PAYLOAD + 3 + (FP_MAX_PAYLOAD + 3) / 254 + 2)

enum {
  FP_MSG_APP_TO_SAFETY = 0x01,
  FP_MSG_SAFETY_TO_APP = 0x02,
  FP_MSG_REMOTE = 0x10
};

/* ESP32 -> STM32, 50 Hz */
typedef struct {
  uint16_t seq;
  bool req_motion, req_blades, req_stop;
  uint8_t app_mode; /* mission state, informational */
} fp_app_msg_t;

/* STM32 -> ESP32, 50 Hz */
typedef struct {
  uint16_t seq;
  uint8_t state;
  uint16_t causes;
  uint8_t outputs; /* bit0 drive, bit1 pedal_hold, bit2 pto, bit3 seat_emulate, bit4 beeper */
  uint16_t supply_mv;
  int16_t tilt_cdeg;
  uint16_t remote_age_ms;
} fp_safety_msg_t;

/* Remote -> machine (LoRa), 10 Hz */
typedef struct {
  uint32_t remote_id;
  uint32_t counter;
  bool estop, arm, deadman, pause, resume;
  uint8_t battery_pct;
} fp_remote_msg_t;

uint16_t fp_crc16(const uint8_t* data, size_t len);
size_t fp_cobs_encode(const uint8_t* in, size_t len, uint8_t* out); /* out >= len + len/254 + 1 */
size_t fp_cobs_decode(const uint8_t* in, size_t len, uint8_t* out); /* returns 0 on error */
uint64_t fp_siphash24(const uint8_t key[16], const uint8_t* data, size_t len);

/* Encode a full frame including the trailing 0x00 delimiter. Return frame length. */
size_t fp_encode_app(const fp_app_msg_t* m, uint8_t* frame);
size_t fp_encode_safety(const fp_safety_msg_t* m, uint8_t* frame);
size_t fp_encode_remote(const fp_remote_msg_t* m, const uint8_t key[16], uint8_t* frame);

/* Decode one frame (without the delimiter). Returns message type, or 0 on CRC/format error. */
uint8_t fp_decode(const uint8_t* frame, size_t len, uint8_t* payload, size_t* payload_len);
bool fp_parse_app(const uint8_t* p, size_t n, fp_app_msg_t* m);
bool fp_parse_safety(const uint8_t* p, size_t n, fp_safety_msg_t* m);
/* Verifies the tag and that counter > *last_counter; updates *last_counter on success. */
bool fp_parse_remote(const uint8_t* p, size_t n, const uint8_t key[16], uint32_t* last_counter,
                     fp_remote_msg_t* m);

/* Streaming receiver: feed bytes, get complete decoded payloads. */
typedef struct {
  uint8_t buf[FP_MAX_FRAME];
  size_t len;
  bool overflow;
} fp_rx_t;
void fp_rx_init(fp_rx_t* rx);
/* Returns message type when a valid frame completes (payload copied out), else 0. */
uint8_t fp_rx_byte(fp_rx_t* rx, uint8_t byte, uint8_t* payload, size_t* payload_len);

#ifdef __cplusplus
}
#endif
#endif
