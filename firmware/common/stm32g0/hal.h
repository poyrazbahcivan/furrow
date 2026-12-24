#ifndef FURROW_HAL_H
#define FURROW_HAL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void hal_init(void);                 /* clocks, GPIO, USART1, SPI1, I2C1, ADC, SysTick, IWDG */
void hal_watchdog_kick(void);
uint32_t hal_millis(void);
bool hal_tick_pending(void);         /* set by SysTick every 1 ms, cleared on read */
void hal_pin_write(uint8_t pin, bool v);
bool hal_pin_read(uint8_t pin);
/* USART1 */
bool hal_link_getc(uint8_t* b);      /* from the RX ring (filled by interrupt) */
void hal_link_write(const uint8_t* d, size_t n);
/* SPI1 / LoRa */
uint8_t hal_spi_xfer(uint8_t b);
void hal_delay_us(uint32_t us);
/* I2C1 */
bool hal_i2c_read(uint8_t addr, uint8_t reg, uint8_t* d, size_t n);
bool hal_i2c_write(uint8_t addr, uint8_t reg, uint8_t v);
/* ADC */
uint16_t hal_adc_mv(void);           /* ADC_IN0 in mV at the pin */
/* Monotonic value log in the last flash page. The remote uses it as its boot epoch counter; the
 * supervisor uses it for the highest remote epoch it has accepted. Both are replay protection
 * across power cycles. hal_log_append programs one double word (about 85 us, flash reads stall
 * meanwhile, so the supervisor calls it only while disarmed). It never erases: hal_log_prepare,
 * called before hal_init starts the watchdog, compacts a nearly full page at boot. */
void hal_log_prepare(void);
uint32_t hal_log_read(void);           /* newest valid entry, 0 if the log is empty */
bool hal_log_append(uint32_t v);       /* false if the page is full (cannot happen after prepare) */
uint32_t hal_epoch_next(void);         /* hal_log_append(hal_log_read() + 1), returns the new value */
/* Image integrity */
bool hal_flash_crc_ok(void);
#endif
