#pragma once
// Base station to kit correction-link key (SipHash-2-4, 128-bit). tools/pair.py --base writes
// rtk_pairing_local.h for this firmware and the base station. Without it, corrections are refused.
#include <cstdint>
#if __has_include("rtk_pairing_local.h")
#include "rtk_pairing_local.h"
#else
constexpr bool kRtkPaired = false;
constexpr uint8_t kRtkKey[16] = {};
#endif
