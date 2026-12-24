/*
 * Furrow safety supervisor logic (runs on the STM32G0 safety MCU, 1 kHz).
 *
 * Pure function of (state, inputs, dt) -> (state', outputs). No I/O, no globals, no heap, so the
 * same C file is compiled into the safety firmware and into the host model checker
 * (tests/test_safety_model.cpp), which explores every reachable state against the requirements
 * in docs/safety/requirements.md (S1..S12).
 *
 * Final actuators (all de-energise to safe):
 *   drive_a / drive_b : two series switches feeding the actuator H-bridges (dual channel)
 *   pedal_hold        : electromagnetic release on the hydrostatic pedal link; off = pedal
 *                       springs to neutral (hydrostatic braking)
 *   pto               : PTO clutch permit (blades)
 *   seat_emulate      : OEM seat-switch emulation; off = the mower's own interlock kills the engine
 *                       whenever the PTO is engaged or the transmission is out of neutral
 */
#ifndef FURROW_SAFETY_H
#define FURROW_SAFETY_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  FS_INIT = 0,       /* power-on self test, outputs off */
  FS_SAFE = 1,       /* stopped, may be armed */
  FS_ARMED = 2,      /* engine permitted; motion only on request */
  FS_STOPPED = 3,    /* a stop cause occurred; latched until reset with all causes clear */
  FS_FAULT = 4       /* internal fault (wiring, relay weld, self test); power cycle required */
} fs_state_id_t;

/* Latched cause bits. */
enum {
  FS_C_ESTOP_LOCAL = 1u << 0,
  FS_C_ESTOP_REMOTE = 1u << 1,
  FS_C_REMOTE_LINK = 1u << 2,
  FS_C_BUMPER = 1u << 3,
  FS_C_TILT = 1u << 4,
  FS_C_APP_HEARTBEAT = 1u << 5,
  FS_C_UNDERVOLT = 1u << 6,
  FS_C_DEADMAN = 1u << 7,       /* only when deadman_required */
  FS_C_APP_STOP = 1u << 8,      /* application requested a protective stop */
  /* Internal faults (FS_FAULT) */
  FS_F_DISCREPANCY = 1u << 12,  /* e-stop channels A/B disagree */
  FS_F_RELAY_FB = 1u << 13,     /* drive switch feedback does not follow command */
  FS_F_SELFTEST = 1u << 14
};

typedef struct {
  uint16_t remote_timeout_ms;     /* dead-man heartbeat timeout, default 300 */
  uint16_t app_timeout_ms;        /* ESP32 heartbeat timeout, default 100 */
  uint16_t discrepancy_ms;        /* A/B disagreement tolerance, default 50 */
  uint16_t relay_fb_ms;           /* relay feedback tolerance, default 30 */
  uint16_t selftest_ms;           /* default 200 */
  uint16_t undervolt_mv;          /* default 10500 */
  uint16_t undervolt_ms;          /* default 100 */
  int32_t tilt_limit_mdeg;        /* default 20000 (20 degrees) */
  bool deadman_required;          /* hold-to-run on the remote for any motion */
} fs_config_t;

typedef struct {
  bool estop_a, estop_b;          /* machine e-stop chain, true = closed (healthy) */
  bool bumper;                    /* true = pressed */
  bool remote_estop;              /* true = remote e-stop button pressed (from a valid frame) */
  bool remote_arm;                /* remote arm button (edge-detected internally) */
  bool remote_deadman;            /* remote hold-to-run button held */
  uint16_t remote_hb_age_ms;      /* age of last authenticated remote frame */
  uint16_t app_hb_age_ms;         /* age of last valid ESP32 frame */
  bool app_req_motion;            /* ESP32 requests motion (pedal hold) */
  bool app_req_blades;            /* ESP32 requests PTO */
  bool app_req_stop;              /* ESP32 requests a protective stop */
  bool reset_btn;                 /* local reset/arm button (edge-detected internally) */
  bool fb_drive_a, fb_drive_b;    /* drive switch feedback, true = closed */
  int32_t tilt_mdeg;              /* max(|roll|,|pitch|) from the safety MCU's own accelerometer */
  uint16_t supply_mv;
} fs_inputs_t;

typedef struct {
  bool drive_a, drive_b;
  bool pedal_hold;
  bool pto;
  bool seat_emulate;
  bool beeper;
  uint8_t state;                  /* fs_state_id_t */
  uint16_t causes;                /* latched cause bits */
} fs_outputs_t;

typedef struct {
  uint8_t state;
  uint16_t causes;
  uint16_t t_state_ms;            /* time in current state (saturating) */
  uint16_t t_discrepancy_ms;
  uint16_t t_relay_ms;
  uint16_t t_undervolt_ms;
  bool prev_reset, prev_arm;
  bool cmd_drive;                 /* last commanded drive switch state */
} fs_state_t;

void fs_default_config(fs_config_t* cfg);
void fs_init(fs_state_t* s);
/* Advance by dt_ms (1..100). Outputs are always written. */
void fs_step(fs_state_t* s, const fs_config_t* cfg, const fs_inputs_t* in, uint16_t dt_ms, fs_outputs_t* out);
/* Current stop causes present in the inputs (not latched). */
uint16_t fs_active_causes(const fs_config_t* cfg, const fs_inputs_t* in);
const char* fs_state_name(uint8_t state);

#ifdef __cplusplus
}
#endif
#endif
