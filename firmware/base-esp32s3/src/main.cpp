// Furrow RTK base station firmware.
//
// 1. Configures the receiver as a base: survey-in (default) or a fixed surveyed position, and
//    RTCM 3 MSM4 output for GPS, GLONASS, Galileo and BeiDou plus the station message.
// 2. Frames RTCM from the receiver's UART, signs and fragments each frame, and broadcasts it
//    over ESP-NOW on the kit's Wi-Fi channel.
//
// Receiver commands follow the Unicore N4 command set (MODE BASE, RTCMxxxx COMn rate); check them
// against the reference manual for the module's firmware version before field use.
#include <Arduino.h>
#include <Network.h>
#include <Preferences.h>
#include <WiFi.h>
#include <driver/uart.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include "furrow/rtcm.hpp"
#include "rtk_pairing.h"

namespace {
constexpr int kGnssUart = 1, kGnssTx = 17, kGnssRx = 18, kGnssBaud = 115200;
constexpr int kLed = 2;                 // status LED: slow blink surveying, solid broadcasting
constexpr uint8_t kChannel = 6;         // must match the kit's access point channel (net.cpp)
const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint32_t g_session = 0, g_counter = 0, g_sent = 0, g_sendFail = 0, g_lastFrameMs = 0;

void gnssWrite(const char* s) { uart_write_bytes(static_cast<uart_port_t>(kGnssUart), s, strlen(s)); }

void configureReceiver() {
  Preferences p;
  p.begin("furrow-base", true);
  const String fixed = p.getString("fixed", "");  // "lat lon height", set over USB with: fixed <lat> <lon> <h>
  p.end();
  gnssWrite("UNLOG COM1\r\n");
  if (fixed.length() > 0) {
    const String cmd = "MODE BASE " + fixed + "\r\n";
    gnssWrite(cmd.c_str());
  } else {
    gnssWrite("MODE BASE TIME 120 2\r\n");  // survey-in: 120 s, stop early once within 2 m
  }
  static const char* kOut[] = {"RTCM1006 COM1 10\r\n", "RTCM1033 COM1 10\r\n", "RTCM1074 COM1 1\r\n",
                               "RTCM1084 COM1 1\r\n", "RTCM1094 COM1 1\r\n", "RTCM1124 COM1 1\r\n"};
  for (const char* c : kOut) gnssWrite(c);
}

void usbCommands() {
  static String line;
  while (Serial.available()) {
    const char c = char(Serial.read());
    if (c != '\n') { if (c != '\r' && line.length() < 96) line += c; continue; }
    if (line.startsWith("fixed ")) {
      Preferences p;
      p.begin("furrow-base", false);
      p.putString("fixed", line.substring(6));
      p.end();
      Serial.println("base: fixed position saved; restarting");
      delay(200);
      ESP.restart();
    } else if (line == "survey") {
      Preferences p;
      p.begin("furrow-base", false);
      p.remove("fixed");
      p.end();
      Serial.println("base: survey-in mode saved; restarting");
      delay(200);
      ESP.restart();
    } else if (line == "status") {
      Serial.printf("base: session %08lx frames %lu send failures %lu\n", (unsigned long)g_session,
                    (unsigned long)g_sent, (unsigned long)g_sendFail);
    }
    line = "";
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(kLed, OUTPUT);
  uart_config_t c = {};
  c.baud_rate = kGnssBaud;
  c.data_bits = UART_DATA_8_BITS;
  c.parity = UART_PARITY_DISABLE;
  c.stop_bits = UART_STOP_BITS_1;
  c.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  c.source_clk = UART_SCLK_DEFAULT;
  uart_driver_install(static_cast<uart_port_t>(kGnssUart), 4096, 0, 0, nullptr, 0);
  uart_param_config(static_cast<uart_port_t>(kGnssUart), &c);
  uart_set_pin(static_cast<uart_port_t>(kGnssUart), kGnssTx, kGnssRx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

  if (!kRtkPaired) {
    Serial.println("base: not paired (tools/pair.py --base); not broadcasting");
  }
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(kChannel, WIFI_SECOND_CHAN_NONE);
  esp_now_init();
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, kBroadcast, 6);
  peer.channel = kChannel;
  peer.ifidx = WIFI_IF_STA;
  esp_now_add_peer(&peer);
  g_session = esp_random();
  configureReceiver();
  Serial.printf("base: session %08lx, channel %u\n", (unsigned long)g_session, kChannel);
}

void loop() {
  static furrow::rtcm::Framer framer;
  static furrow::rtcm::Packet pk[furrow::rtcm::kMaxFragments];
  uint8_t buf[256];
  const int n = uart_read_bytes(static_cast<uart_port_t>(kGnssUart), buf, sizeof buf, pdMS_TO_TICKS(20));
  for (int i = 0; i < n; ++i) {
    if (!framer.push(buf[i])) continue;
    g_lastFrameMs = millis();
    if (!kRtkPaired) continue;
    const size_t k = furrow::rtcm::fragment(framer.frame(), framer.size(), g_session, ++g_counter, kRtkKey, pk,
                                            furrow::rtcm::kMaxFragments);
    for (size_t j = 0; j < k; ++j) {
      if (esp_now_send(kBroadcast, pk[j].data, pk[j].size) == ESP_OK) ++g_sent; else ++g_sendFail;
      delayMicroseconds(800);  // pace fragments; ESP-NOW has a small transmit queue
    }
  }
  const bool live = g_lastFrameMs && millis() - g_lastFrameMs < 3000;
  digitalWrite(kLed, live ? HIGH : (millis() / 500) % 2);
  usbCommands();
}
