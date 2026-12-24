/* Furrow safety board (STM32G071KBU6, UFQFPN32) pin map. Must match hardware/main-board schematic. */
#ifndef FURROW_BOARD_H
#define FURROW_BOARD_H

/* Port letters: 0 = A, 1 = B, 2 = C */
#define PIN(port, n) (((port) << 4) | (n))
#define PIN_PORT(p) ((p) >> 4)
#define PIN_NUM(p) ((p) & 15)

/* Port D exists on this package (PD0..PD3); PA15 and PB3..PB5 do not (UFQFPN32, KiCad symbol
 * MCU_ST_STM32G0:STM32G071KBUxN). */

/* Link to the ESP32-S3 (USART2, AF1 on PA2/PA3), 460800 8N1 */
#define P_LINK_TX PIN(0, 2)
#define P_LINK_RX PIN(0, 3)
#define LINK_BAUD 460800u

/* SX1262 LoRa module (SPI1, AF0) */
#define P_LORA_SCK PIN(0, 5)
#define P_LORA_MISO PIN(0, 6)
#define P_LORA_MOSI PIN(0, 7)
#define P_LORA_NSS PIN(0, 4)
#define P_LORA_BUSY PIN(1, 0)
#define P_LORA_DIO1 PIN(1, 1)
#define P_LORA_NRST PIN(0, 8)

/* LIS3DH accelerometer (I2C1, AF6), address 0x19 (SDO/SA0 tied high, CS tied high = I2C) */
#define P_I2C_SCL PIN(1, 6)
#define P_I2C_SDA PIN(1, 7)
#define ACC_ADDR 0x19u

/* Supply sense: 12 V rail through 100k/10k divider on ADC_IN0 */
#define P_VSENSE PIN(0, 0)
#define VSENSE_NUM 11u
#define VSENSE_DEN 1u

/* Inputs (external pull-ups / pull-downs fitted; see schematic) */
#define P_ESTOP_A PIN(0, 1)   /* NC loop, high = closed = released (healthy) */
#define P_ESTOP_B PIN(0, 11)  /* NO contact to 3V3, pull-down: low = open = released (healthy) */
#define P_BUMPER PIN(0, 12)   /* high = pressed */
#define P_RESET PIN(2, 6)     /* high = pressed */
#define P_FB_A PIN(3, 0)      /* high-side switch A output (mid node) sense, high = live */
#define P_FB_B PIN(3, 1)      /* high-side switch B output (actuator rail) sense, high = live */

/* Outputs (all active high; BTS7004 inputs have internal pull-downs, FET gates 100k pull-downs:
 * reset or brown-out = de-energised = safe) */
#define P_DRIVE_A PIN(1, 8)
#define P_DRIVE_B PIN(1, 9)
#define P_PEDAL_HOLD PIN(3, 2)
#define P_PTO PIN(3, 3)
#define P_SEAT_EMU PIN(2, 14)
#define P_BEEPER PIN(2, 15)
#define P_LED PIN(1, 15)


#define BOARD_OUTPUT_PINS {P_DRIVE_A, P_DRIVE_B, P_PEDAL_HOLD, P_PTO, P_SEAT_EMU, P_BEEPER, P_LED}
#define BOARD_INPUT_PINS {P_ESTOP_A, P_ESTOP_B, P_BUMPER, P_RESET, P_FB_A, P_FB_B}

#endif
