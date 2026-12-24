/*
 * Minimal Semtech SX1262 LoRa driver (receive for the safety MCU, transmit for the remote).
 * Bus access goes through a small ops table so the driver is host-tested against a mock.
 * Radio profile (both ends): 915 MHz ISM, SF7, BW 500 kHz, CR 4/5, explicit header, CRC on.
 * BW 500 kHz keeps a ~23-byte remote frame at ~15 ms airtime (10 Hz -> 15 % duty) and meets the
 * FCC 15.247 DTS >= 500 kHz 6 dB bandwidth rule without frequency hopping.
 */
#ifndef FURROW_SX1262_H
#define FURROW_SX1262_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  void* ctx;
  void (*select)(void* ctx, bool on);           /* NSS low when on */
  uint8_t (*xfer)(void* ctx, uint8_t b);        /* full-duplex byte */
  bool (*busy)(void* ctx);                      /* BUSY pin */
  void (*delay_us)(void* ctx, uint32_t us);
  void (*reset)(void* ctx, bool asserted);      /* NRESET low when asserted */
} sx_bus_t;

typedef struct {
  uint32_t freq_hz;      /* default 915000000 */
  uint8_t sf;            /* 7 */
  uint8_t bw;            /* SX126x code: 0x06 = 500 kHz */
  uint8_t cr;            /* 0x01 = 4/5 */
  int8_t tx_dbm;         /* remote only, default 14 */
  bool tcxo;             /* DIO3 drives a 1.8 V TCXO (most modules) */
  bool dio2_rf_switch;
} sx_config_t;

enum {
  SX_IRQ_TX_DONE = 1u << 0,
  SX_IRQ_RX_DONE = 1u << 1,
  SX_IRQ_HEADER_ERR = 1u << 5,
  SX_IRQ_CRC_ERR = 1u << 6,
  SX_IRQ_TIMEOUT = 1u << 9
};

void sx_default_config(sx_config_t* c);
/* Returns false if the chip does not answer (BUSY stuck or bad status). */
bool sx_init(const sx_bus_t* bus, const sx_config_t* c);
void sx_start_rx(const sx_bus_t* bus);          /* continuous receive */
uint16_t sx_irq_status(const sx_bus_t* bus);
void sx_clear_irq(const sx_bus_t* bus, uint16_t mask);
/* After RX_DONE: copy the packet (max cap bytes). Returns length, 0 on CRC/header error. */
size_t sx_read_packet(const sx_bus_t* bus, uint8_t* buf, size_t cap, int16_t* rssi_dbm);
void sx_transmit(const sx_bus_t* bus, const uint8_t* buf, uint8_t len); /* returns at once; poll TX_DONE */
uint32_t sx_freq_word(uint32_t freq_hz);       /* exposed for tests */

#ifdef __cplusplus
}
#endif
#endif
