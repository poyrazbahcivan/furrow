// OTA signing public key: ECDSA P-256, uncompressed point (0x04 || X || Y). All zero = OTA disabled
// until a key is provisioned with
//   python3 tools/sign_firmware.py keygen --out ~/.config/furrow/ota-signing.key
// which keeps the private key outside the repository and regenerates this header.
#pragma once
#include <cstdint>
static const uint8_t kOtaPublicKey[65] = {0};
static constexpr bool kOtaPublicKeyProvisioned = false;
#define FURROW_FW_VERSION "0.1.0"
