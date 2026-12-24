#pragma once
#include <cstdint>
namespace fw {
void startTasks();
void startNetwork();
void startCorrections();            // after startNetwork: ESP-NOW shares the AP channel
uint32_t correctionAgeMs();         // UINT32_MAX until the first correction
uint32_t correctionsRejected();
}
