#include "remote_app.h"

#include <string.h>

#define RA_DEBOUNCE_MS 10u

void ra_init(ra_t* r, const uint8_t key[16], uint32_t remote_id, uint32_t epoch) {
  memset(r, 0, sizeof *r);
  memcpy(r->key, key, 16);
  r->remote_id = remote_id;
  r->estop = true; /* until the contacts have been read */
  ra_set_epoch(r, epoch);
}

void ra_set_epoch(ra_t* r, uint32_t epoch) {
  r->epoch = epoch & 0xFFFFu;
  r->index = 0;
  r->need_epoch = epoch > 0xFFFFu; /* epoch space exhausted: the remote must be re-paired */
}

bool ra_tick(ra_t* r, const ra_pins_t* p) {
  const bool raw[4] = {p->arm_low, p->deadman_low, p->pause_low, p->resume_low};
  for (int i = 0; i < 4; ++i) {
    if (raw[i] == r->btn[i]) {
      r->db[i] = 0;
    } else if (++r->db[i] >= RA_DEBOUNCE_MS) {
      r->btn[i] = raw[i];
      r->db[i] = 0;
    }
  }
  /* Healthy released state: NC closed AND NO open. Anything else (pressed, a broken wire, a welded
   * contact) is an e-stop. */
  const bool released = p->estop_nc_low && !p->estop_no_low;
  const bool changed = r->estop != !released;
  r->estop = !released;
  return changed;
}

uint8_t ra_battery_pct(uint16_t mv) {
  /* 1S Li-ion, piecewise linear on a typical 0.2C discharge curve */
  static const uint16_t v[] = {3300, 3500, 3650, 3750, 3850, 3950, 4100, 4200};
  static const uint8_t pc[] = {0, 5, 20, 40, 60, 75, 92, 100};
  if (mv <= v[0]) return 0;
  for (int i = 1; i < 8; ++i)
    if (mv <= v[i]) return (uint8_t)(pc[i - 1] + (uint32_t)(pc[i] - pc[i - 1]) * (mv - v[i - 1]) / (v[i] - v[i - 1]));
  return 100;
}

size_t ra_frame(ra_t* r, uint16_t batt_mv, uint8_t* frame) {
  if (r->need_epoch || r->index > 0xFFFFu) {
    r->need_epoch = true;
    return 0;
  }
  fp_remote_msg_t m;
  m.remote_id = r->remote_id;
  m.counter = (r->epoch << 16) | r->index++;
  m.estop = r->estop;
  m.arm = r->btn[0];
  m.deadman = r->btn[1];
  m.pause = r->btn[2];
  m.resume = r->btn[3];
  m.battery_pct = ra_battery_pct(batt_mv);
  return fp_encode_remote(&m, r->key, frame);
}
