#include "safety_app.h"

#include <string.h>

#define SA_DEBOUNCE_MS 5u
#define SA_TILT_STALE_MS 100u  /* accelerometer silent this long -> treat as tilted (fail safe) */
#define SA_WELD_TEST_MS 20u    /* < the state machine's 30 ms relay feedback tolerance */

static uint16_t age_ms(bool seen, uint32_t last, uint32_t now) {
  if (!seen) return 0xFFFFu;
  const uint32_t a = now - last;
  return a > 0xFFFFu ? 0xFFFFu : (uint16_t)a;
}

static void debounce(uint8_t* cnt, bool* state, bool raw) {
  if (raw == *state) {
    *cnt = 0;
  } else if (++*cnt >= SA_DEBOUNCE_MS) {
    *state = raw;
    *cnt = 0;
  }
}

void sa_init(sa_t* s, const uint8_t key[16], uint32_t remote_id) {
  memset(s, 0, sizeof *s);
  fs_init(&s->fs);
  fs_default_config(&s->cfg);
  fp_rx_init(&s->rx);
  memcpy(s->key, key, 16);
  s->remote_id = remote_id;
  s->tilt_mdeg = 0;
}

void sa_restore_remote_epoch(sa_t* s, uint32_t saved_epoch) {
  if (saved_epoch >= 0xFFFFu) {          /* epoch space used up: nothing is accepted until re-pairing */
    s->remote_counter = 0xFFFFFFFFu;
    s->remote_epoch_saved = 0xFFFFu;
    return;
  }
  s->remote_epoch_saved = (uint16_t)saved_epoch;
  s->remote_counter = (saved_epoch << 16) | 0xFFFFu;  /* next acceptable counter: epoch saved + 1 */
}

uint16_t sa_remote_epoch_to_save(const sa_t* s) {
  return s->fs.state == FS_ARMED ? 0 : s->remote_epoch_pending;
}

void sa_remote_epoch_saved(sa_t* s) {
  if (s->remote_epoch_pending > s->remote_epoch_saved) s->remote_epoch_saved = s->remote_epoch_pending;
  s->remote_epoch_pending = 0;
}

void sa_on_uart_byte(sa_t* s, uint8_t b, uint32_t now_ms) {
  uint8_t payload[FP_MAX_PAYLOAD + 2];
  size_t n = 0;
  if (fp_rx_byte(&s->rx, b, payload, &n) != FP_MSG_APP_TO_SAFETY) return;
  fp_app_msg_t m;
  if (!fp_parse_app(payload, n, &m)) return;
  /* A frozen sender repeating one buffer must not count as alive: the sequence must advance. */
  if (s->app_seen && m.seq == s->app_last_seq) return;
  s->app = m;
  s->app_last_seq = m.seq;
  s->app_last_ms = now_ms;
  s->app_seen = true;
}

bool sa_on_lora_packet(sa_t* s, const uint8_t* pkt, size_t n, uint32_t now_ms) {
  uint8_t payload[FP_MAX_PAYLOAD + 2];
  size_t pn = 0;
  if (n == 0 || n > FP_MAX_FRAME) goto reject;
  /* Packets carry a COBS frame; accept with or without the trailing delimiter. */
  if (pkt[n - 1] == 0) --n;
  if (fp_decode(pkt, n, payload, &pn) != FP_MSG_REMOTE) goto reject;
  fp_remote_msg_t m;
  uint32_t ctr = s->remote_counter;
  if (!fp_parse_remote(payload, pn, s->key, &ctr, &m)) goto reject;
  if (m.remote_id != s->remote_id) goto reject;
  s->remote_counter = ctr;
  if ((uint16_t)(ctr >> 16) > s->remote_epoch_saved) s->remote_epoch_pending = (uint16_t)(ctr >> 16);
  s->remote = m;
  s->remote_last_ms = now_ms;
  s->remote_seen = true;
  return true;
reject:
  ++s->remote_rejects;
  return false;
}

const fs_outputs_t* sa_step(sa_t* s, const sa_pins_t* p, uint32_t now_ms) {
  debounce(&s->db_bumper, &s->bumper, p->bumper_pressed);
  debounce(&s->db_reset, &s->reset, p->reset_pressed);
  if (p->tilt_valid) {
    s->tilt_bad_ms = 0;
    s->tilt_mdeg = p->tilt_mdeg;
  } else if (s->tilt_bad_ms < 0xFFFFu) {
    ++s->tilt_bad_ms;
  }
  fs_inputs_t in;
  in.estop_a = p->estop_a_closed;
  in.estop_b = !p->estop_b_pressed;
  in.bumper = s->bumper;
  in.reset_btn = s->reset;
  const uint16_t rage = age_ms(s->remote_seen, s->remote_last_ms, now_ms);
  const bool remote_fresh = rage <= s->cfg.remote_timeout_ms;
  /* Remote buttons only count while the link is fresh; a stale "estop released" is not trusted,
   * but the link-loss cause stops the machine anyway. */
  in.remote_estop = remote_fresh && s->remote.estop;
  in.remote_arm = remote_fresh && s->remote.arm;
  in.remote_deadman = remote_fresh && s->remote.deadman;
  in.remote_hb_age_ms = rage;
  const uint16_t aage = age_ms(s->app_seen, s->app_last_ms, now_ms);
  const bool app_fresh = aage <= s->cfg.app_timeout_ms;
  in.app_hb_age_ms = aage;
  in.app_req_motion = app_fresh && s->app.req_motion;
  in.app_req_blades = app_fresh && s->app.req_blades;
  in.app_req_stop = app_fresh && s->app.req_stop;
  in.fb_drive_a = p->fb_drive_a;
  in.fb_drive_b = p->fb_drive_b;
  in.tilt_mdeg = s->tilt_bad_ms > SA_TILT_STALE_MS ? 90000 : s->tilt_mdeg;
  in.supply_mv = p->supply_mv;
  s->supply_mv = p->supply_mv;
  s->remote_age_ms = rage;
  /* The state machine sees "B commanded" during the weld test; its feedback check compares fb_b
   * with that, and 20 ms of mismatch stays inside its 30 ms tolerance. */
  fs_step(&s->fs, &s->cfg, &in, 1, &s->out);
  s->pins = s->out;
  if (s->out.drive_b && !s->prev_cmd_b) s->weld_test_ms = SA_WELD_TEST_MS;
  s->prev_cmd_b = s->out.drive_b;
  if (!s->out.drive_b) s->weld_test_ms = 0;
  if (s->weld_test_ms > 0) {
    --s->weld_test_ms;
    s->pins.drive_b = false;
    s->pins.pedal_hold = s->pins.pto = false; /* nothing moves before the chain is proven */
    if (p->fb_drive_b) {                      /* rail live with B open: B is welded */
      s->fs.causes |= FS_F_RELAY_FB;
      ++s->weld_faults;
    }
  }
  return &s->pins;
}

size_t sa_status_frame(sa_t* s, uint8_t* frame) {
  fp_safety_msg_t m;
  m.seq = s->tx_seq++;
  m.state = s->out.state;
  m.causes = s->out.causes;
  m.outputs = (uint8_t)((s->out.drive_a && s->out.drive_b ? 1u : 0u) | (s->out.pedal_hold ? 2u : 0u) |
                        (s->out.pto ? 4u : 0u) | (s->out.seat_emulate ? 8u : 0u) | (s->out.beeper ? 16u : 0u));
  m.supply_mv = s->supply_mv;
  m.tilt_cdeg = (int16_t)(s->tilt_mdeg / 10);
  m.remote_age_ms = s->remote_age_ms;
  return fp_encode_safety(&m, frame);
}
