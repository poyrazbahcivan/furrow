#include "pairing.h"
/* DEVELOPMENT KEY ONLY. Never ship: tools/pair.py generates a random per-machine key. */
const uint8_t furrow_pairing_key[16] = {0x46, 0x55, 0x52, 0x52, 0x4F, 0x57, 0x2D, 0x44,
                                        0x45, 0x56, 0x2D, 0x4F, 0x4E, 0x4C, 0x59, 0x21};
const uint32_t furrow_pairing_remote_id = 0x00000001u;
