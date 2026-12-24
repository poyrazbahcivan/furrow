/*
 * Safety MCU application glue: everything between the pins/radios and the pure state machine
 * (core/safety/furrow_safety.c). Hardware-free, so the whole thing runs in host tests
 * (tests/test_safety_app.cpp) with simulated pins, UART bytes and LoRa packets.
 */
#ifndef FURROW_SAFETY_APP_H
#define FURROW_SAFETY_APP_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "furrow_protocol.h"
#include "furrow_safety.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Raw pin levels as read (polarity handled here, not by the caller). */
typedef struct {
  bool estop_a_closed;   /* channel A: NC contact loop, high = closed */
  bool estop_b_open;     /* channel B: diverse NO contact, high = open (pressed) */
  bool bumper_pressed;
  bool reset_pressed;
  bool fb_drive_a, fb_drive_b;
  uint16_t supply_mv;
  int32_t tilt_mdeg;
  bool tilt_valid;       /* accelerometer answered this cycle */
} sa_pins_t;

typedef struct {
  fs_state_t fs;
  fs_config_t cfg;
  fp_rx_t rx;
  uint8_t key[16];
  uint32_t remote_id;
  /* App link */
  uint32_t app_last_ms;
  bool app_seen;
  uint16_t app_last_seq;
  fp_app_msg_t app;
  /* Remote link */
  uint32_t remote_last_ms;
  bool remote_seen;
  uint32_t remote_counter;
  fp_remote_msg_t remote;
  uint32_t remote_rejects;
  /* Debounce (5 ms) for mechanical buttons; e-stop channels are NOT debounced (the state machine's
   * 50 ms discrepancy window is the filter, and a stop must never wait). */
  uint8_t db_bumper, db_reset;
  bool bumper, reset;
  /* Tilt sensor health */
  uint16_t tilt_bad_ms;
  int32_t tilt_mdeg;
  /* Status TX */
  uint16_t tx_seq;
  uint16_t supply_mv, remote_age_ms;
  fs_outputs_t out;
} sa_t;

void sa_init(sa_t* s, const uint8_t key[16], uint32_t remote_id);
void sa_on_uart_byte(sa_t* s, uint8_t b, uint32_t now_ms);
/* LoRa packet = one protocol frame without the trailing delimiter. */
bool sa_on_lora_packet(sa_t* s, const uint8_t* pkt, size_t n, uint32_t now_ms);
/* 1 kHz tick. Returns the outputs to apply to the pins. */
const fs_outputs_t* sa_step(sa_t* s, const sa_pins_t* pins, uint32_t now_ms);
/* Status frame for the ESP32 (call at 50 Hz). Returns frame length. */
size_t sa_status_frame(sa_t* s, uint8_t* frame);

#ifdef __cplusplus
}
#endif
#endif
