/* Furrow dead-man remote firmware (STM32G071 + SX1262). Sends an authenticated state frame every
 * 100 ms, and immediately when the e-stop changes. Silence is itself a stop: the machine's safety
 * MCU stops within 300 ms of the last valid frame. */
#include "board.h"
#include "hal.h"
#include "pairing.h"
#include "remote_app.h"
#include "sx1262.h"

static void lora_select(void* c, bool on) { (void)c; hal_pin_write(P_LORA_NSS, !on); }
static uint8_t lora_xfer(void* c, uint8_t b) { (void)c; return hal_spi_xfer(b); }
static bool lora_busy(void* c) { (void)c; return hal_pin_read(P_LORA_BUSY); }
static void lora_delay(void* c, uint32_t us) { (void)c; hal_delay_us(us); }
static void lora_reset(void* c, bool a) { (void)c; hal_pin_write(P_LORA_NRST, !a); }
static const sx_bus_t g_lora = {0, lora_select, lora_xfer, lora_busy, lora_delay, lora_reset};

static ra_t g_ra;

int main(void) {
  hal_log_prepare(); /* before the watchdog starts: may erase the log page */
  hal_init();
  if (!hal_flash_crc_ok()) {
    /* Corrupted image: never transmit. Silence is a stop at the machine. */
    for (;;) {
      hal_watchdog_kick();
      hal_pin_write(P_LED, (hal_millis() / 50) & 1u);
    }
  }
  ra_init(&g_ra, furrow_pairing_key, furrow_pairing_remote_id, hal_epoch_next());
  sx_config_t rc;
  sx_default_config(&rc);
  rc.tx_dbm = 14;
  bool radio = sx_init(&g_lora, &rc);
  uint32_t last_tx = 0;
  bool tx_busy = false;
  uint32_t tx_start = 0;
  for (;;) {
    while (!hal_tick_pending()) {}
    const uint32_t now = hal_millis();
    hal_watchdog_kick();
    ra_pins_t p;
    p.estop_nc_low = !hal_pin_read(P_ESTOP_NC);
    p.estop_no_low = !hal_pin_read(P_ESTOP_NO);
    p.arm_low = !hal_pin_read(P_ARM);
    p.deadman_low = !hal_pin_read(P_DEADMAN);
    p.pause_low = !hal_pin_read(P_PAUSE);
    p.resume_low = !hal_pin_read(P_RESUME);
    const bool urgent = ra_tick(&g_ra, &p);

    if (tx_busy && (hal_pin_read(P_LORA_DIO1) || now - tx_start > 50)) {
      sx_clear_irq(&g_lora, 0xFFFFu);
      tx_busy = false;
    }
    if (!radio) {
      radio = sx_init(&g_lora, &rc);  /* keep retrying; the machine is stopped meanwhile */
      continue;
    }
    if (!tx_busy && (urgent || now - last_tx >= 100)) {
      uint8_t frame[FP_MAX_FRAME];
      size_t n = ra_frame(&g_ra, (uint16_t)(hal_adc_mv() * VSENSE_NUM / VSENSE_DEN), frame);
      if (n == 0) {
        ra_set_epoch(&g_ra, hal_epoch_next());
        n = ra_frame(&g_ra, (uint16_t)(hal_adc_mv() * VSENSE_NUM / VSENSE_DEN), frame);
      }
      if (n > 1) {
        sx_transmit(&g_lora, frame, (uint8_t)(n - 1)); /* the LoRa packet length replaces the delimiter */
        tx_busy = true;
        tx_start = now;
        last_tx = now;
      }
    }
    /* LED: fast blink while e-stop asserted, short pulse each frame otherwise */
    hal_pin_write(P_LED, g_ra.estop ? ((now / 100) & 1u) : (now - last_tx < 15));
  }
}
