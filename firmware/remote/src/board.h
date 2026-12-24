/* Furrow dead-man remote (STM32G071KBU6 + SX1262 module). Must match hardware/remote schematic. */
#ifndef FURROW_BOARD_H
#define FURROW_BOARD_H

#define PIN(port, n) (((port) << 4) | (n))
#define PIN_PORT(p) ((p) >> 4)
#define PIN_NUM(p) ((p) & 15)

/* SX1262 (SPI1, AF0), same wiring as the machine's safety board */
#define P_LORA_SCK PIN(0, 5)
#define P_LORA_MISO PIN(0, 6)
#define P_LORA_MOSI PIN(0, 7)
#define P_LORA_NSS PIN(0, 4)
#define P_LORA_BUSY PIN(1, 0)
#define P_LORA_DIO1 PIN(1, 1)
#define P_LORA_NRST PIN(0, 8)

/* 1S Li-ion cell through a 1:2 divider on ADC_IN0 */
#define P_VSENSE PIN(0, 0)
#define VSENSE_NUM 2u
#define VSENSE_DEN 1u

/* Buttons switch to ground (internal pull-ups): pressed = low.
 * E-stop: latching mushroom with one NC and one NO contact block (two diverse channels). */
#define P_ESTOP_NC PIN(0, 1)  /* low = contact closed = released (healthy) */
#define P_ESTOP_NO PIN(0, 2)  /* high = contact open = released (healthy) */
#define P_ARM PIN(0, 3)
#define P_DEADMAN PIN(0, 11)  /* hold-to-run trigger */
#define P_PAUSE PIN(0, 12)
#define P_RESUME PIN(0, 15)
#define P_LED PIN(1, 5)
#define P_VIBRATE PIN(1, 8)

#define BOARD_OUTPUT_PINS {P_LED, P_VIBRATE}
#define BOARD_INPUT_PINS {P_ESTOP_NC, P_ESTOP_NO, P_ARM, P_DEADMAN, P_PAUSE, P_RESUME}
#define BOARD_PULLUP_PINS {P_ESTOP_NC, P_ESTOP_NO, P_ARM, P_DEADMAN, P_PAUSE, P_RESUME}

#endif
