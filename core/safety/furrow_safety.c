#include "furrow_safety.h"

#define FS_START_WARNING_MS 2000u

static uint16_t sat_add(uint16_t a, uint16_t b) {
  uint32_t s = (uint32_t)a + b;
  return s > 0xFFFFu ? 0xFFFFu : (uint16_t)s;
}

void fs_default_config(fs_config_t* c) {
  c->remote_timeout_ms = 300;
  c->app_timeout_ms = 100;
  c->discrepancy_ms = 50;
  c->relay_fb_ms = 30;
  c->selftest_ms = 200;
  c->undervolt_mv = 10500;
  c->undervolt_ms = 100;
  c->tilt_limit_mdeg = 20000;
  c->deadman_required = false;
}

void fs_init(fs_state_t* s) {
  s->state = FS_INIT;
  s->causes = 0;
  s->t_state_ms = 0;
  s->t_discrepancy_ms = 0;
  s->t_relay_ms = 0;
  s->t_undervolt_ms = 0;
  s->prev_reset = true; /* a button held at power-on is not an edge */
  s->prev_arm = true;
  s->cmd_drive = false;
}

uint16_t fs_active_causes(const fs_config_t* c, const fs_inputs_t* in) {
  uint16_t k = 0;
  if (!in->estop_a || !in->estop_b) k |= FS_C_ESTOP_LOCAL;
  if (in->remote_estop) k |= FS_C_ESTOP_REMOTE;
  if (in->remote_hb_age_ms > c->remote_timeout_ms) k |= FS_C_REMOTE_LINK;
  if (in->bumper) k |= FS_C_BUMPER;
  if (in->tilt_mdeg > c->tilt_limit_mdeg || in->tilt_mdeg < -c->tilt_limit_mdeg) k |= FS_C_TILT;
  if (in->app_hb_age_ms > c->app_timeout_ms) k |= FS_C_APP_HEARTBEAT;
  if (in->app_req_stop) k |= FS_C_APP_STOP;
  return k;
}

static void enter(fs_state_t* s, uint8_t st) {
  if (s->state != st) {
    s->state = st;
    s->t_state_ms = 0;
  }
}

void fs_step(fs_state_t* s, const fs_config_t* c, const fs_inputs_t* in, uint16_t dt, fs_outputs_t* out) {
  const bool reset_edge = in->reset_btn && !s->prev_reset;
  const bool arm_edge = in->remote_arm && !s->prev_arm;
  const bool ack = reset_edge || arm_edge;
  s->prev_reset = in->reset_btn;
  s->prev_arm = in->remote_arm;
  s->t_state_ms = sat_add(s->t_state_ms, dt);

  /* ---- Internal fault monitors (independent of state) ---- */
  if (in->estop_a != in->estop_b) s->t_discrepancy_ms = sat_add(s->t_discrepancy_ms, dt);
  else s->t_discrepancy_ms = 0;
  if (s->t_discrepancy_ms > c->discrepancy_ms) s->causes |= FS_F_DISCREPANCY;

  if (in->fb_drive_a != s->cmd_drive || in->fb_drive_b != s->cmd_drive)
    s->t_relay_ms = sat_add(s->t_relay_ms, dt);
  else
    s->t_relay_ms = 0;
  if (s->t_relay_ms > c->relay_fb_ms) s->causes |= FS_F_RELAY_FB;

  if (in->supply_mv < c->undervolt_mv) s->t_undervolt_ms = sat_add(s->t_undervolt_ms, dt);
  else s->t_undervolt_ms = 0;

  uint16_t active = fs_active_causes(c, in);
  if (s->t_undervolt_ms > c->undervolt_ms) active |= FS_C_UNDERVOLT;

  if (s->causes & (FS_F_DISCREPANCY | FS_F_RELAY_FB | FS_F_SELFTEST)) enter(s, FS_FAULT);

  /* ---- State machine ---- */
  switch (s->state) {
    case FS_INIT:
      if (s->t_state_ms >= c->selftest_ms) {
        if (in->fb_drive_a || in->fb_drive_b) {
          s->causes |= FS_F_SELFTEST;
          enter(s, FS_FAULT);
        } else {
          enter(s, FS_SAFE);
        }
      }
      break;
    case FS_SAFE:
      if (ack && active == 0) {
        s->causes = 0;
        enter(s, FS_ARMED);
      }
      break;
    case FS_ARMED:
      if (active != 0) {
        s->causes |= active;
        enter(s, FS_STOPPED);
      }
      break;
    case FS_STOPPED:
      /* Acknowledge only when every cause has cleared; returns to SAFE, never straight to ARMED. */
      if (ack && active == 0) {
        s->causes = 0;
        enter(s, FS_SAFE);
      }
      break;
    case FS_FAULT:
    default:
      s->state = FS_FAULT;
      break;
  }

  /* ---- Outputs (computed from the new state only) ---- */
  const bool armed = s->state == FS_ARMED;
  const bool warned = armed && s->t_state_ms >= FS_START_WARNING_MS;
  const bool operator_ok = !c->deadman_required || in->remote_deadman;
  out->drive_a = armed;
  out->drive_b = armed;
  out->seat_emulate = armed;
  out->pedal_hold = warned && in->app_req_motion && operator_ok;
  out->pto = warned && in->app_req_blades && operator_ok;
  out->beeper = (armed && !warned) || s->state == FS_STOPPED || s->state == FS_FAULT;
  out->state = s->state;
  out->causes = s->causes;
  s->cmd_drive = armed;
}

const char* fs_state_name(uint8_t st) {
  switch (st) {
    case FS_INIT: return "INIT";
    case FS_SAFE: return "SAFE";
    case FS_ARMED: return "ARMED";
    case FS_STOPPED: return "STOPPED";
    case FS_FAULT: return "FAULT";
    default: return "?";
  }
}
