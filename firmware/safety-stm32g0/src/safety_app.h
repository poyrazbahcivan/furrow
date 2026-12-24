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
  bool estop_b_pressed;  /* channel B: diverse NO contact to 3V3 with pull-down, high = closed = pressed */
  bool bumper_pressed;
  bool reset_pressed;
  bool fb_drive_a;       /* high-side switch A output (mid node) is live */
  bool fb_drive_b;       /* switch B output (actuator rail) is live: in series, so live only if A and B conduct */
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
  uint16_t remote_epoch_saved;   /* highest remote epoch already persisted in flash */
  uint16_t remote_epoch_pending; /* newer epoch accepted, to persist when disarmed (0 = none) */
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
  fs_outputs_t out;      /* state machine outputs */
  fs_outputs_t pins;     /* what is actually driven (drive_b delayed by the weld test) */
  bool prev_cmd_b;
  uint8_t weld_test_ms;  /* > 0 while switch B is held open after A closed */
  uint32_t weld_faults;
} sa_t;

void sa_init(sa_t* s, const uint8_t key[16], uint32_t remote_id);
/* Replay protection across supervisor restarts: call after sa_init with the highest remote epoch
 * persisted before the restart. Only frames from a NEWER epoch are accepted afterwards, so frames
 * recorded before the restart cannot be replayed (the operator switches the remote off and on). */
void sa_restore_remote_epoch(sa_t* s, uint32_t saved_epoch);
/* Epoch to persist now (0 = nothing). Returns non-zero only while the state machine is not ARMED,
 * because a flash page erase stalls the CPU. Call sa_remote_epoch_saved() after writing it. */
uint16_t sa_remote_epoch_to_save(const sa_t* s);
void sa_remote_epoch_saved(sa_t* s);
void sa_on_uart_byte(sa_t* s, uint8_t b, uint32_t now_ms);
/* LoRa packet = one protocol frame without the trailing delimiter. */
bool sa_on_lora_packet(sa_t* s, const uint8_t* pkt, size_t n, uint32_t now_ms);
/* 1 kHz tick. Returns the outputs to apply to the pins.
 * Weld test: the two drive switches are in series (A high side, then B). Whenever the state
 * machine closes them, B is held open for SA_WELD_TEST_MS while A closes; the actuator rail must
 * stay dead, otherwise B is welded and the supervisor latches FAULT. A weld of A is caught in
 * every stopped state by the state machine's own feedback check (mid node live while open). */
const fs_outputs_t* sa_step(sa_t* s, const sa_pins_t* pins, uint32_t now_ms);
/* Status frame for the ESP32 (call at 50 Hz). Returns frame length. */
size_t sa_status_frame(sa_t* s, uint8_t* frame);

#ifdef __cplusplus
}
#endif
#endif
