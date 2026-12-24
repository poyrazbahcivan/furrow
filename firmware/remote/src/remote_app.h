/* Remote logic, hardware-free (host-tested in tests/test_safety_app.cpp).
 * Counter = (boot epoch << 16) | frame index: strictly increasing across power cycles because the
 * epoch is persisted in flash (hal_epoch_next), so the machine's replay check holds. */
#ifndef FURROW_REMOTE_APP_H
#define FURROW_REMOTE_APP_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "furrow_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  bool estop_nc_low;   /* NC contact closed (released) */
  bool estop_no_low;   /* NO contact closed (pressed) */
  bool arm_low, deadman_low, pause_low, resume_low;
  uint16_t batt_mv;
} ra_pins_t;

typedef struct {
  uint8_t key[16];
  uint32_t remote_id;
  uint32_t epoch;
  uint32_t index;      /* frames sent in this epoch */
  bool need_epoch;     /* index exhausted: caller must fetch a new epoch before the next frame */
  uint8_t db[4];
  bool btn[4];         /* arm, deadman, pause, resume (debounced) */
  bool estop;
} ra_t;

void ra_init(ra_t* r, const uint8_t key[16], uint32_t remote_id, uint32_t epoch);
void ra_set_epoch(ra_t* r, uint32_t epoch);
/* 1 kHz: debounce buttons (10 ms) and evaluate the e-stop channels (no debounce: a pressed or
 * disagreeing e-stop asserts at once). Returns true if the e-stop state changed (send now). */
bool ra_tick(ra_t* r, const ra_pins_t* p);
/* Build the next frame; returns 0 if a new epoch is needed first. */
size_t ra_frame(ra_t* r, uint16_t batt_mv, uint8_t* frame);
uint8_t ra_battery_pct(uint16_t mv);

#ifdef __cplusplus
}
#endif
#endif
