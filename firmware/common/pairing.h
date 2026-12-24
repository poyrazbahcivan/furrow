/* Remote pairing material. The build writes pairing.c from a key generated at install time
 * (tools/pair.py); the repository holds only a clearly fake development key. */
#ifndef FURROW_PAIRING_H
#define FURROW_PAIRING_H
#include <stdint.h>
extern const uint8_t furrow_pairing_key[16];
extern const uint32_t furrow_pairing_remote_id;
#endif
