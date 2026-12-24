/*
 * Register-level HAL for the STM32G071 (RM0444). No vendor HAL: every register write is visible
 * here and the binary stays small enough to review. Clock: HSI16 -> PLL -> 64 MHz SYSCLK/PCLK.
 */
#include "hal.h"

#include "board.h"

#define REG(addr) (*(volatile uint32_t*)(addr))

/* Base addresses (RM0444 section 2.2) */
#define RCC 0x40021000u
#define FLASH_R 0x40022000u
#define CRC_R 0x40023000u
#define GPIO(port) (0x50000000u + 0x400u * (port))
#define USART1 0x40013800u
#define USART2 0x40004400u
#define LINK_UART USART2
#define SPI1 0x40013000u
#define I2C1 0x40005400u
#define ADC1 0x40012400u
#define IWDG 0x40003000u
#define SYST 0xE000E010u
#define NVIC_ISER 0xE000E100u

/* RCC offsets */
#define RCC_CR (RCC + 0x00)
#define RCC_CFGR (RCC + 0x08)
#define RCC_PLLCFGR (RCC + 0x0C)
#define RCC_IOPENR (RCC + 0x34)
#define RCC_AHBENR (RCC + 0x38)
#define RCC_APBENR1 (RCC + 0x3C)
#define RCC_APBENR2 (RCC + 0x40)
#define RCC_CSR (RCC + 0x60)

/* GPIO offsets */
#define G_MODER 0x00
#define G_OTYPER 0x04
#define G_OSPEEDR 0x08
#define G_PUPDR 0x0C
#define G_IDR 0x10
#define G_BSRR 0x18
#define G_AFRL 0x20
#define G_AFRH 0x24

/* USART offsets */
#define U_CR1 0x00
#define U_CR3 0x08
#define U_BRR 0x0C
#define U_ISR 0x1C
#define U_ICR 0x20
#define U_RDR 0x24
#define U_TDR 0x28

static volatile uint32_t g_ms;
static volatile bool g_tick;
static volatile uint8_t g_rx[256];
static volatile uint8_t g_rx_head, g_rx_tail;

static void gpio_mode(uint8_t pin, uint32_t mode, uint32_t af) {
  const uint32_t base = GPIO(PIN_PORT(pin));
  const uint32_t n = PIN_NUM(pin);
  REG(base + G_MODER) = (REG(base + G_MODER) & ~(3u << (2 * n))) | (mode << (2 * n));
  REG(base + G_OSPEEDR) |= 2u << (2 * n); /* high speed */
  if (mode == 2) {
    const uint32_t r = n < 8 ? G_AFRL : G_AFRH;
    const uint32_t sh = 4 * (n & 7);
    REG(base + r) = (REG(base + r) & ~(15u << sh)) | (af << sh);
  }
}

void hal_pin_write(uint8_t pin, bool v) {
  REG(GPIO(PIN_PORT(pin)) + G_BSRR) = v ? (1u << PIN_NUM(pin)) : (1u << (PIN_NUM(pin) + 16));
}

bool hal_pin_read(uint8_t pin) { return (REG(GPIO(PIN_PORT(pin)) + G_IDR) >> PIN_NUM(pin)) & 1u; }

static void clock_init(void) {
  REG(FLASH_R + 0x00) = (REG(FLASH_R + 0x00) & ~7u) | 2u | (1u << 8) | (1u << 9); /* 2 WS, prefetch, I-cache */
  while ((REG(FLASH_R + 0x00) & 7u) != 2u) {}
  /* PLL: src HSI16 (2), M = 1 (0), N = 8, R = 2 (1), R enabled -> 64 MHz */
  REG(RCC_PLLCFGR) = 2u | (0u << 4) | (8u << 8) | (1u << 28) | (1u << 29);
  REG(RCC_CR) |= 1u << 24;
  while (!(REG(RCC_CR) & (1u << 25))) {}
  REG(RCC_CFGR) = (REG(RCC_CFGR) & ~7u) | 2u; /* SW = PLLRCLK */
  while (((REG(RCC_CFGR) >> 3) & 7u) != 2u) {}
}

void hal_init(void) {
  clock_init();
  REG(RCC_IOPENR) |= 0xFu;                                 /* GPIOA, B, C, D */
  REG(RCC_AHBENR) |= 1u << 12;                             /* CRC */
  REG(RCC_APBENR1) |= (1u << 21) | (1u << 17);            /* I2C1, USART2 */
  REG(RCC_APBENR2) |= (1u << 12) | (1u << 14) | (1u << 20);/* SPI1, USART1, ADC */

  /* Outputs low first, then switch to output mode (no glitch high). LoRa NSS/NRST idle high. */
  const uint8_t outs[] = BOARD_OUTPUT_PINS;
  for (unsigned i = 0; i < sizeof outs; ++i) {
    hal_pin_write(outs[i], false);
    gpio_mode(outs[i], 1, 0);
  }
  hal_pin_write(P_LORA_NSS, true);
  hal_pin_write(P_LORA_NRST, true);
  gpio_mode(P_LORA_NSS, 1, 0);
  gpio_mode(P_LORA_NRST, 1, 0);
  const uint8_t ins[] = BOARD_INPUT_PINS;
  for (unsigned i = 0; i < sizeof ins; ++i) gpio_mode(ins[i], 0, 0);
  /* Internal pull-ups where the board relies on them (buttons to ground on the remote). */
#ifdef BOARD_PULLUP_PINS
  {
    const uint8_t pu[] = BOARD_PULLUP_PINS;
    for (unsigned i = 0; i < sizeof pu; ++i) {
      const uint32_t base = GPIO(PIN_PORT(pu[i]));
      const uint32_t n = PIN_NUM(pu[i]);
      REG(base + G_PUPDR) = (REG(base + G_PUPDR) & ~(3u << (2 * n))) | (1u << (2 * n));
    }
  }
#endif
  gpio_mode(P_VSENSE, 3, 0);
  gpio_mode(P_LORA_BUSY, 0, 0);
  gpio_mode(P_LORA_DIO1, 0, 0);

#ifdef P_LINK_TX
  /* USART2 (PA2 TX, PA3 RX, AF1). USART2 clock = PCLK 64 MHz. */
  gpio_mode(P_LINK_TX, 2, 1);
  gpio_mode(P_LINK_RX, 2, 1);
  REG(LINK_UART + U_BRR) = (64000000u + LINK_BAUD / 2) / LINK_BAUD;
  REG(LINK_UART + U_CR3) = 1u << 12;                     /* OVRDIS: overrun never blocks RX */
  REG(LINK_UART + U_CR1) = (1u << 5) | (1u << 3) | (1u << 2) | 1u; /* RXNEIE, TE, RE, UE */
  REG(NVIC_ISER) = 1u << 28;                             /* USART2 IRQ */
#endif

  /* SPI1 master, mode 0, fPCLK/8 = 8 MHz (SX1262 max 16 MHz), 8-bit, software NSS */
  gpio_mode(P_LORA_SCK, 2, 0);
  gpio_mode(P_LORA_MISO, 2, 0);
  gpio_mode(P_LORA_MOSI, 2, 0);
  REG(SPI1 + 0x04) = (7u << 8) | (1u << 12);             /* CR2: DS = 8 bit, FRXTH */
  REG(SPI1 + 0x00) = (1u << 2) | (2u << 3) | (1u << 8) | (1u << 9) | (1u << 6); /* MSTR, BR=/8, SSI, SSM, SPE */

#ifdef P_I2C_SCL
  /* I2C1, 400 kHz timing for I2CCLK = PCLK = 64 MHz (RM0444 table, verify on bench) */
  gpio_mode(P_I2C_SCL, 2, 6);
  gpio_mode(P_I2C_SDA, 2, 6);
  REG(GPIO(PIN_PORT(P_I2C_SCL)) + G_OTYPER) |= (1u << PIN_NUM(P_I2C_SCL)) | (1u << PIN_NUM(P_I2C_SDA));
  REG(I2C1 + 0x10) = 0x00C12166u;                        /* TIMINGR */
  REG(I2C1 + 0x00) = 1u;                                 /* PE */
#endif

  /* ADC: sync clock PCLK/2, voltage regulator, calibration, channel 0, 39.5-cycle sampling */
  REG(ADC1 + 0x10) = 1u << 30;                           /* CFGR2 CKMODE = PCLK/2 */
  REG(ADC1 + 0x08) = 1u << 28;                           /* ADVREGEN */
  hal_delay_us(30);
  REG(ADC1 + 0x08) |= 1u << 31;                          /* ADCAL */
  while (REG(ADC1 + 0x08) & (1u << 31)) {}
  REG(ADC1 + 0x14) = 4u;                                 /* SMPR: 39.5 cycles */
  REG(ADC1 + 0x28) = 1u;                                 /* CHSELR: IN0 */
  REG(ADC1 + 0x00) = 1u;                                 /* clear ADRDY */
  REG(ADC1 + 0x08) |= 1u;                                /* ADEN */
  while (!(REG(ADC1 + 0x00) & 1u)) {}

  /* SysTick 1 kHz */
  REG(SYST + 0x04) = 64000u - 1u;
  REG(SYST + 0x08) = 0;
  REG(SYST + 0x00) = 7u;

  /* Independent watchdog: LSI 32 kHz / 4 = 8 kHz, reload 160 -> 20 ms. A stalled loop resets the
   * MCU, and reset de-energises every output (external pull-downs). */
  REG(IWDG + 0x00) = 0xCCCCu;
  REG(IWDG + 0x00) = 0x5555u;
  REG(IWDG + 0x04) = 0u;
  REG(IWDG + 0x08) = 160u;
  while (REG(IWDG + 0x0C) & 7u) {}
  REG(IWDG + 0x00) = 0xAAAAu;
}

void hal_watchdog_kick(void) { REG(IWDG + 0x00) = 0xAAAAu; }
uint32_t hal_millis(void) { return g_ms; }

bool hal_tick_pending(void) {
  if (!g_tick) return false;
  g_tick = false;
  return true;
}

void SysTick_Handler(void) {
  ++g_ms;
  g_tick = true;
}

void USART2_IRQHandler(void) {
  while (REG(LINK_UART + U_ISR) & (1u << 5)) { /* RXNE */
    const uint8_t b = (uint8_t)REG(LINK_UART + U_RDR);
    const uint8_t next = (uint8_t)(g_rx_head + 1);
    if (next != g_rx_tail) {
      g_rx[g_rx_head] = b;
      g_rx_head = next;
    }
  }
  REG(LINK_UART + U_ICR) = 0xFFFFFFFFu;
}

bool hal_link_getc(uint8_t* b) {
  if (g_rx_tail == g_rx_head) return false;
  *b = g_rx[g_rx_tail];
  g_rx_tail = (uint8_t)(g_rx_tail + 1);
  return true;
}

void hal_link_write(const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    while (!(REG(LINK_UART + U_ISR) & (1u << 7))) {} /* TXE */
    REG(LINK_UART + U_TDR) = d[i];
  }
}

uint8_t hal_spi_xfer(uint8_t b) {
  while (!(REG(SPI1 + 0x08) & 2u)) {}             /* TXE */
  *(volatile uint8_t*)(SPI1 + 0x0C) = b;          /* 8-bit access, else the FIFO packs two bytes */
  while (!(REG(SPI1 + 0x08) & 1u)) {}             /* RXNE */
  return *(volatile uint8_t*)(SPI1 + 0x0C);
}

void hal_delay_us(uint32_t us) {
  /* ~4 cycles per iteration at 64 MHz -> 16 iterations per microsecond */
  for (volatile uint32_t i = 0; i < us * 16u; ++i) {}
}

static bool i2c_wait(uint32_t flag) {
  for (uint32_t i = 0; i < 20000; ++i) {
    const uint32_t isr = REG(I2C1 + 0x18);
    if (isr & (1u << 4)) { /* NACKF */
      REG(I2C1 + 0x1C) = 1u << 4;
      return false;
    }
    if (isr & flag) return true;
  }
  return false;
}

bool hal_i2c_write(uint8_t addr, uint8_t reg, uint8_t v) {
  REG(I2C1 + 0x04) = ((uint32_t)addr << 1) | (2u << 16) | (1u << 25) | (1u << 13); /* NBYTES 2, AUTOEND, START */
  if (!i2c_wait(1u << 1)) return false;
  REG(I2C1 + 0x28) = reg;
  if (!i2c_wait(1u << 1)) return false;
  REG(I2C1 + 0x28) = v;
  if (!i2c_wait(1u << 5)) return false; /* STOPF */
  REG(I2C1 + 0x1C) = 1u << 5;
  return true;
}

bool hal_i2c_read(uint8_t addr, uint8_t reg, uint8_t* d, size_t n) {
  REG(I2C1 + 0x04) = ((uint32_t)addr << 1) | (1u << 16) | (1u << 13); /* write reg, no AUTOEND */
  if (!i2c_wait(1u << 1)) return false;
  REG(I2C1 + 0x28) = reg;
  if (!i2c_wait(1u << 6)) return false; /* TC */
  REG(I2C1 + 0x04) = ((uint32_t)addr << 1) | (1u << 10) | ((uint32_t)n << 16) | (1u << 25) | (1u << 13);
  for (size_t i = 0; i < n; ++i) {
    if (!i2c_wait(1u << 2)) return false;
    d[i] = (uint8_t)REG(I2C1 + 0x24);
  }
  if (!i2c_wait(1u << 5)) return false;
  REG(I2C1 + 0x1C) = 1u << 5;
  return true;
}

uint16_t hal_adc_mv(void) {
  REG(ADC1 + 0x08) |= 1u << 2; /* ADSTART */
  while (!(REG(ADC1 + 0x00) & (1u << 2))) {}
  const uint32_t raw = REG(ADC1 + 0x40) & 0xFFFu;
  return (uint16_t)((raw * 3300u) / 4095u);
}

/* The post-link step (tools/patch_crc.py) stores the CRC-32 of [__flash_start, __crc_word) in
 * __crc_word. The CRC unit's default polynomial/init match zlib's crc32 with bit reversal set. */
extern const uint32_t __flash_start[];
extern const uint32_t __crc_word[];

bool hal_flash_crc_ok(void) {
  REG(CRC_R + 0x08) = (1u << 0) | (3u << 5) | (1u << 7); /* RESET, REV_IN = by word, REV_OUT */
  for (const uint32_t* p = __flash_start; p < __crc_word; ++p) REG(CRC_R + 0x00) = *p;
  return (REG(CRC_R + 0x00) ^ 0xFFFFFFFFu) == *__crc_word;
}

/* ---- Boot-epoch log in the last flash page (2 KiB = 256 double words). Each entry is
 * {epoch, ~epoch}; the newest valid entry wins. One double-word program per boot, one page erase
 * every 256 boots: ~10k erase cycles -> 2.5 million boots. */
#define FLASH_KEYR (FLASH_R + 0x08)
#define FLASH_SR (FLASH_R + 0x10)
#define FLASH_CR (FLASH_R + 0x14)
#define EPOCH_PAGE 63u
#define EPOCH_ADDR (0x08000000u + EPOCH_PAGE * 2048u)

static void flash_wait(void) {
  while (REG(FLASH_SR) & (1u << 16)) {} /* BSY1 */
}

static void flash_unlock(void) {
  if (REG(FLASH_CR) & (1u << 31)) {
    REG(FLASH_KEYR) = 0x45670123u;
    REG(FLASH_KEYR) = 0xCDEF89ABu;
  }
}

static unsigned log_scan(uint32_t* last_out) {
  const volatile uint32_t* log = (const volatile uint32_t*)EPOCH_ADDR;
  uint32_t last = 0;
  unsigned free_slot = 256;
  for (unsigned i = 0; i < 256; ++i) {
    const uint32_t a = log[2 * i], b = log[2 * i + 1];
    if (a == 0xFFFFFFFFu && b == 0xFFFFFFFFu) {
      free_slot = i;
      break;
    }
    if ((a ^ b) == 0xFFFFFFFFu && a > last) last = a;
  }
  *last_out = last;
  return free_slot;
}

uint32_t hal_log_read(void) {
  uint32_t last;
  (void)log_scan(&last);
  return last;
}

static void log_program(unsigned slot, uint32_t v) {
  REG(FLASH_CR) = 1u; /* PG */
  volatile uint32_t* dst = (volatile uint32_t*)(EPOCH_ADDR + 8u * slot);
  dst[0] = v;
  dst[1] = ~v;
  flash_wait();
  REG(FLASH_CR) = 0;
}

/* Called first thing in main, BEFORE hal_init starts the 20 ms watchdog: a page erase takes 22 to
 * 40 ms and would be cut short by it. If the page is (nearly) full, erase it and carry the newest
 * value over, so runtime appends never need an erase. */
void hal_log_prepare(void) {
  uint32_t last;
  const unsigned free_slot = log_scan(&last);
  if (free_slot < 192) return;
  flash_unlock();
  flash_wait();
  REG(FLASH_SR) = 0xFFFFu;
  REG(FLASH_CR) = (1u << 1) | (EPOCH_PAGE << 3);
  REG(FLASH_CR) |= 1u << 16; /* STRT */
  flash_wait();
  REG(FLASH_CR) = 0;
  if (last) log_program(0, last);
  REG(FLASH_CR) |= 1u << 31; /* relock */
}

bool hal_log_append(uint32_t v) {
  uint32_t last;
  const unsigned free_slot = log_scan(&last);
  if (v <= last) return true;     /* the log only moves forward */
  if (free_slot == 256) return false;  /* full: never erase at runtime (see hal_log_prepare) */
  flash_unlock();
  flash_wait();
  REG(FLASH_SR) = 0xFFFFu; /* clear error flags */
  log_program(free_slot, v);
  REG(FLASH_CR) |= 1u << 31; /* relock */
  return true;
}

uint32_t hal_epoch_next(void) {
  const uint32_t next = hal_log_read() + 1;
  hal_log_append(next);
  return next;
}
