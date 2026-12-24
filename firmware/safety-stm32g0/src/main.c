/* Furrow safety supervisor firmware (STM32G071). 1 kHz super-loop, no RTOS, no heap. */
#include "board.h"
#include "hal.h"
#include "pairing.h"
#include "safety_app.h"
#include "sx1262.h"
#include "tilt.h"

static sa_t g_sa;

/* SX1262 bus glue */
static void lora_select(void* c, bool on) { (void)c; hal_pin_write(P_LORA_NSS, !on); }
static uint8_t lora_xfer(void* c, uint8_t b) { (void)c; return hal_spi_xfer(b); }
static bool lora_busy(void* c) { (void)c; return hal_pin_read(P_LORA_BUSY); }
static void lora_delay(void* c, uint32_t us) { (void)c; hal_delay_us(us); }
static void lora_reset(void* c, bool a) { (void)c; hal_pin_write(P_LORA_NRST, !a); }
static const sx_bus_t g_lora = {0, lora_select, lora_xfer, lora_busy, lora_delay, lora_reset};

/* LIS3DH: WHO_AM_I 0x0F = 0x33; CTRL_REG1 0x20 = 0x57 (100 Hz, X/Y/Z on); CTRL_REG4 0x23 = 0x88
 * (block data update, +-2 g, high-resolution 12-bit -> 1 mg/LSB) */
static bool acc_init(void) {
  uint8_t who = 0;
  if (!hal_i2c_read(ACC_ADDR, 0x0F, &who, 1) || who != 0x33) return false;
  return hal_i2c_write(ACC_ADDR, 0x20, 0x57) && hal_i2c_write(ACC_ADDR, 0x23, 0x88);
}

static bool acc_tilt(int32_t* mdeg) {
  uint8_t d[6];
  if (!hal_i2c_read(ACC_ADDR, 0x28 | 0x80, d, 6)) return false; /* MSB of SUB = auto-increment */
  const int32_t x = (int16_t)(d[0] | d[1] << 8) >> 4;
  const int32_t y = (int16_t)(d[2] | d[3] << 8) >> 4;
  const int32_t z = (int16_t)(d[4] | d[5] << 8) >> 4;
  /* Plausibility: |g| within 0.5..1.5 g (1 mg/LSB) */
  const int64_t g2 = (int64_t)x * x + (int64_t)y * y + (int64_t)z * z;
  if (g2 < 500LL * 500 || g2 > 1500LL * 1500) return false;
  *mdeg = ft_tilt_mdeg(x, y, z);
  return true;
}

static void apply(const fs_outputs_t* o) {
  hal_pin_write(P_DRIVE_A, o->drive_a);
  hal_pin_write(P_DRIVE_B, o->drive_b);
  hal_pin_write(P_PEDAL_HOLD, o->pedal_hold);
  hal_pin_write(P_PTO, o->pto);
  hal_pin_write(P_SEAT_EMU, o->seat_emulate);
  hal_pin_write(P_BEEPER, o->beeper);
}

int main(void) {
  hal_log_prepare(); /* before the watchdog starts: may erase the log page */
  hal_init();
  sa_init(&g_sa, furrow_pairing_key, furrow_pairing_remote_id);
  sa_restore_remote_epoch(&g_sa, hal_log_read());
  if (!hal_flash_crc_ok()) g_sa.fs.causes |= FS_F_SELFTEST; /* corrupted image: latch FAULT */
  sx_config_t rc;
  sx_default_config(&rc);
  const bool lora_ok = sx_init(&g_lora, &rc);
  if (lora_ok) sx_start_rx(&g_lora);
  bool acc_ok = acc_init();
  int32_t tilt = 0;
  bool tilt_valid = false;
  uint32_t last_status = 0, last_acc = 0;

  for (;;) {
    while (!hal_tick_pending()) {}
    const uint32_t now = hal_millis();
    hal_watchdog_kick();

    uint8_t b;
    while (hal_link_getc(&b)) sa_on_uart_byte(&g_sa, b, now);

    if (lora_ok && hal_pin_read(P_LORA_DIO1)) {
      uint8_t pkt[64];
      const size_t n = sx_read_packet(&g_lora, pkt, sizeof pkt, 0);
      if (n) sa_on_lora_packet(&g_sa, pkt, n, now);
    }

    if (now - last_acc >= 10) { /* 100 Hz tilt */
      last_acc = now;
      if (!acc_ok) acc_ok = acc_init();
      tilt_valid = acc_ok && acc_tilt(&tilt);
    }

    sa_pins_t p;
    p.estop_a_closed = hal_pin_read(P_ESTOP_A);
    p.estop_b_pressed = hal_pin_read(P_ESTOP_B);
    p.bumper_pressed = hal_pin_read(P_BUMPER);
    p.reset_pressed = hal_pin_read(P_RESET);
    p.fb_drive_a = hal_pin_read(P_FB_A);
    p.fb_drive_b = hal_pin_read(P_FB_B);
    p.supply_mv = (uint16_t)(hal_adc_mv() * VSENSE_NUM / VSENSE_DEN);
    p.tilt_mdeg = tilt;
    p.tilt_valid = tilt_valid;
    apply(sa_step(&g_sa, &p, now));
    hal_pin_write(P_LED, (now / (g_sa.out.state == FS_ARMED ? 100 : 500)) & 1u);

    /* Persist a newer remote epoch (replay protection across restarts); outputs are off here. */
    const uint16_t ep = sa_remote_epoch_to_save(&g_sa);
    if (ep && hal_log_append(ep)) sa_remote_epoch_saved(&g_sa);

    if (now - last_status >= 20) { /* 50 Hz status to the ESP32 */
      last_status = now;
      uint8_t frame[FP_MAX_FRAME];
      hal_link_write(frame, sa_status_frame(&g_sa, frame));
    }
  }
}
