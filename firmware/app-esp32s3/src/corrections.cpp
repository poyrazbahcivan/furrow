// RTK corrections from the Furrow base station: ESP-NOW broadcast on the kit's AP channel, signed
// with the paired key (furrow::rtcm), reassembled and written into the UM982's port. The UM982
// accepts RTCM 3 on the same UART it reports on.
//
// Corrections are application-domain data: losing or corrupting them degrades positioning (RTK
// float), which the autopilot already handles by pausing; it never affects the stop chain.
#include <Arduino.h>
#include <WiFi.h>
#include <driver/uart.h>
#include <esp_now.h>

#include "board.hpp"
#include "furrow/rtcm.hpp"
#include "rtk_pairing.h"
#include "tasks.hpp"

namespace fw {
namespace {

struct Rx {
  uint8_t data[furrow::rtcm::kPacketMax];
  uint8_t len;
};
QueueHandle_t g_rxQ = nullptr;
volatile uint32_t g_lastMs = 0, g_frames = 0, g_rejected = 0;

void onRecv(const esp_now_recv_info_t*, const uint8_t* data, int len) {
  if (len <= 0 || len > int(furrow::rtcm::kPacketMax) || data[0] != 'F' || data[1] != 'C') return;
  Rx r;
  memcpy(r.data, data, size_t(len));
  r.len = uint8_t(len);
  xQueueSend(g_rxQ, &r, 0);  // drop when full: corrections are a stream, newer ones follow
}

void correctionTask(void*) {
  furrow::rtcm::Reassembler ra;
  Rx r;
  for (;;) {
    if (xQueueReceive(g_rxQ, &r, portMAX_DELAY) != pdTRUE) continue;
    using R = furrow::rtcm::Reassembler::Result;
    const R res = ra.accept(r.data, r.len, kRtkKey);
    if (res == R::Complete) {
      uart_write_bytes(static_cast<uart_port_t>(board::kGnssUart), ra.message(), ra.size());
      g_lastMs = millis();
      g_frames = g_frames + 1;
    } else if (res != R::Partial) {
      g_rejected = g_rejected + 1;
    }
  }
}

}  // namespace

uint32_t correctionAgeMs() { return g_frames ? millis() - g_lastMs : UINT32_MAX; }
uint32_t correctionsRejected() { return g_rejected; }

void startCorrections() {
  if (!kRtkPaired) {
    Serial.println("furrow: no base station paired (tools/pair.py --base); RTK corrections disabled");
    return;
  }
  g_rxQ = xQueueCreate(32, sizeof(Rx));
  if (esp_now_init() != ESP_OK) {
    Serial.println("furrow: ESP-NOW init failed; RTK corrections disabled");
    return;
  }
  esp_now_register_recv_cb(onRecv);
  xTaskCreatePinnedToCore(correctionTask, "rtcm", 4096, nullptr, 11, nullptr, 0);
}

}  // namespace fw
