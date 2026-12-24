#include "sx1262.h"

/* Opcodes (SX1261/2 datasheet rev 2.1, section 13). */
#define OP_SET_STANDBY 0x80
#define OP_SET_PACKET_TYPE 0x8A
#define OP_SET_RF_FREQ 0x86
#define OP_SET_PA_CONFIG 0x95
#define OP_SET_TX_PARAMS 0x8E
#define OP_SET_MOD_PARAMS 0x8B
#define OP_SET_PKT_PARAMS 0x8C
#define OP_SET_BUF_BASE 0x8F
#define OP_SET_DIO_IRQ 0x08
#define OP_SET_DIO2_RFSW 0x9D
#define OP_SET_DIO3_TCXO 0x97
#define OP_SET_REGULATOR 0x96
#define OP_CALIBRATE 0x89
#define OP_SET_RX 0x82
#define OP_SET_TX 0x83
#define OP_GET_IRQ 0x12
#define OP_CLR_IRQ 0x02
#define OP_GET_RX_BUF 0x13
#define OP_GET_PKT_STATUS 0x14
#define OP_READ_BUF 0x1E
#define OP_WRITE_BUF 0x0E
#define OP_WRITE_REG 0x0D
#define OP_GET_STATUS 0xC0
#define REG_SYNC_WORD 0x0740

static bool wait_ready(const sx_bus_t* b) {
  for (uint32_t i = 0; i < 20000; ++i) { /* ~20 ms worst case */
    if (!b->busy(b->ctx)) return true;
    b->delay_us(b->ctx, 1);
  }
  return false;
}

static bool cmd(const sx_bus_t* b, uint8_t op, const uint8_t* args, size_t n) {
  if (!wait_ready(b)) return false;
  b->select(b->ctx, true);
  b->xfer(b->ctx, op);
  for (size_t i = 0; i < n; ++i) b->xfer(b->ctx, args[i]);
  b->select(b->ctx, false);
  return true;
}

/* Read command: opcode, then one status/NOP byte, then n result bytes. */
static bool cmd_read(const sx_bus_t* b, uint8_t op, uint8_t* out, size_t n) {
  if (!wait_ready(b)) return false;
  b->select(b->ctx, true);
  b->xfer(b->ctx, op);
  b->xfer(b->ctx, 0x00);
  for (size_t i = 0; i < n; ++i) out[i] = b->xfer(b->ctx, 0x00);
  b->select(b->ctx, false);
  return true;
}

uint32_t sx_freq_word(uint32_t f) {
  /* RF = f * 2^25 / 32 MHz, exact in 64-bit integer arithmetic. */
  return (uint32_t)(((uint64_t)f << 25) / 32000000u);
}

void sx_default_config(sx_config_t* c) {
  c->freq_hz = 915000000u;
  c->sf = 7;
  c->bw = 0x06;
  c->cr = 0x01;
  c->tx_dbm = 14;
  c->tcxo = true;
  c->dio2_rf_switch = true;
}

bool sx_init(const sx_bus_t* b, const sx_config_t* c) {
  b->reset(b->ctx, true);
  b->delay_us(b->ctx, 200);
  b->reset(b->ctx, false);
  b->delay_us(b->ctx, 5000);
  uint8_t a[8];
  a[0] = 0x00; /* STDBY_RC */
  if (!cmd(b, OP_SET_STANDBY, a, 1)) return false;
  uint8_t st = 0;
  if (!cmd_read(b, OP_GET_STATUS, &st, 0)) return false;
  if (c->tcxo) {
    a[0] = 0x02; /* 1.8 V */
    a[1] = 0x00; a[2] = 0x01; a[3] = 0x40; /* 5 ms in 15.625 us steps = 320 */
    cmd(b, OP_SET_DIO3_TCXO, a, 4);
  }
  a[0] = 0x01; /* DC-DC */
  cmd(b, OP_SET_REGULATOR, a, 1);
  a[0] = 0x7F; /* calibrate all blocks */
  cmd(b, OP_CALIBRATE, a, 1);
  if (!wait_ready(b)) return false;
  if (c->dio2_rf_switch) {
    a[0] = 0x01;
    cmd(b, OP_SET_DIO2_RFSW, a, 1);
  }
  a[0] = 0x01; /* LoRa */
  cmd(b, OP_SET_PACKET_TYPE, a, 1);
  const uint32_t fw = sx_freq_word(c->freq_hz);
  a[0] = (uint8_t)(fw >> 24); a[1] = (uint8_t)(fw >> 16); a[2] = (uint8_t)(fw >> 8); a[3] = (uint8_t)fw;
  cmd(b, OP_SET_RF_FREQ, a, 4);
  /* PA: SX1262 high-power PA, settings for <= +22 dBm (datasheet table 13-21). */
  a[0] = 0x04; a[1] = 0x07; a[2] = 0x00; a[3] = 0x01;
  cmd(b, OP_SET_PA_CONFIG, a, 4);
  a[0] = (uint8_t)c->tx_dbm; a[1] = 0x04; /* 200 us ramp */
  cmd(b, OP_SET_TX_PARAMS, a, 2);
  a[0] = 0x00; a[1] = 0x00; /* tx base, rx base */
  cmd(b, OP_SET_BUF_BASE, a, 2);
  a[0] = c->sf; a[1] = c->bw; a[2] = c->cr; a[3] = 0x00; /* LDRO off (Tsym 0.256 ms) */
  cmd(b, OP_SET_MOD_PARAMS, a, 4);
  a[0] = 0x00; a[1] = 0x0C; /* 12-symbol preamble */
  a[2] = 0x00;              /* explicit header */
  a[3] = 0xFF;              /* max payload */
  a[4] = 0x01;              /* CRC on */
  a[5] = 0x00;              /* standard IQ */
  cmd(b, OP_SET_PKT_PARAMS, a, 6);
  /* Private-network sync word 0x1424 keeps public LoRaWAN traffic out of the receiver. */
  a[0] = (uint8_t)(REG_SYNC_WORD >> 8); a[1] = (uint8_t)REG_SYNC_WORD; a[2] = 0x14; a[3] = 0x24;
  cmd(b, OP_WRITE_REG, a, 4);
  const uint16_t mask = SX_IRQ_TX_DONE | SX_IRQ_RX_DONE | SX_IRQ_HEADER_ERR | SX_IRQ_CRC_ERR | SX_IRQ_TIMEOUT;
  a[0] = (uint8_t)(mask >> 8); a[1] = (uint8_t)mask; /* irq mask */
  a[2] = (uint8_t)(mask >> 8); a[3] = (uint8_t)mask; /* routed to DIO1 */
  a[4] = a[5] = a[6] = a[7] = 0;
  cmd(b, OP_SET_DIO_IRQ, a, 8);
  return wait_ready(b);
}

void sx_start_rx(const sx_bus_t* b) {
  const uint8_t a[3] = {0xFF, 0xFF, 0xFF}; /* continuous */
  cmd(b, OP_SET_RX, a, 3);
}

uint16_t sx_irq_status(const sx_bus_t* b) {
  uint8_t r[2] = {0, 0};
  cmd_read(b, OP_GET_IRQ, r, 2);
  return (uint16_t)((r[0] << 8) | r[1]);
}

void sx_clear_irq(const sx_bus_t* b, uint16_t mask) {
  const uint8_t a[2] = {(uint8_t)(mask >> 8), (uint8_t)mask};
  cmd(b, OP_CLR_IRQ, a, 2);
}

size_t sx_read_packet(const sx_bus_t* b, uint8_t* buf, size_t cap, int16_t* rssi) {
  const uint16_t irq = sx_irq_status(b);
  sx_clear_irq(b, irq);
  if (!(irq & SX_IRQ_RX_DONE) || (irq & (SX_IRQ_CRC_ERR | SX_IRQ_HEADER_ERR))) return 0;
  uint8_t rb[2];
  if (!cmd_read(b, OP_GET_RX_BUF, rb, 2)) return 0;
  size_t n = rb[0];
  if (n > cap) n = cap;
  if (rssi) {
    uint8_t ps[3];
    cmd_read(b, OP_GET_PKT_STATUS, ps, 3);
    *rssi = (int16_t)(-(int16_t)ps[0] / 2);
  }
  if (!wait_ready(b)) return 0;
  b->select(b->ctx, true);
  b->xfer(b->ctx, OP_READ_BUF);
  b->xfer(b->ctx, rb[1]); /* start offset */
  b->xfer(b->ctx, 0x00);  /* status */
  for (size_t i = 0; i < n; ++i) buf[i] = b->xfer(b->ctx, 0x00);
  b->select(b->ctx, false);
  return n;
}

void sx_transmit(const sx_bus_t* b, const uint8_t* buf, uint8_t len) {
  uint8_t a[6] = {0x00, 0x0C, 0x00, len, 0x01, 0x00};
  cmd(b, OP_SET_PKT_PARAMS, a, 6);
  if (!wait_ready(b)) return;
  b->select(b->ctx, true);
  b->xfer(b->ctx, OP_WRITE_BUF);
  b->xfer(b->ctx, 0x00);
  for (uint8_t i = 0; i < len; ++i) b->xfer(b->ctx, buf[i]);
  b->select(b->ctx, false);
  const uint8_t t[3] = {0x00, 0x00, 0x00}; /* no timeout */
  cmd(b, OP_SET_TX, t, 3);
}
