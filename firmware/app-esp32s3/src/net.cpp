// Network: Wi-Fi access point, HTTP + WebSocket API for the Furrow operations app, signed OTA.
//
// Trust model: the network can upload missions, start/pause/resume/abort, and read telemetry. It
// can never arm the machine or bypass a stop: arming needs the physical remote or the reset button
// on the safety MCU, which also owns every final actuator. Requests need the per-machine bearer
// token (generated on first boot, shown once on the USB console, stored in NVS).
#include <Arduino.h>
#include <Network.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <psa/crypto.h>

#include <cmath>
#include <cstring>
#include <string>

#include "drivers.hpp"
#include "ota_pubkey.h"
#include "shared.hpp"
#include "tasks.hpp"

namespace fw {
namespace {

httpd_handle_t g_server = nullptr;
char g_token[33] = {0};
constexpr int kMaxClients = 4;
int g_wsFds[kMaxClients] = {-1, -1, -1, -1};
portMUX_TYPE g_fdMux = portMUX_INITIALIZER_UNLOCKED;

void randomHex(char* out, size_t bytes) {
  static const char* hex = "0123456789abcdef";
  for (size_t i = 0; i < bytes; ++i) {
    const uint8_t b = static_cast<uint8_t>(esp_random());
    out[2 * i] = hex[b >> 4];
    out[2 * i + 1] = hex[b & 15];
  }
  out[2 * bytes] = 0;
}

void loadOrCreateSecrets(String& ssid, String& pass) {
  Preferences p;
  p.begin("furrow-net", false);
  String tok = p.getString("token", "");
  if (tok.length() != 32) {
    char t[33];
    randomHex(t, 16);
    tok = t;
    p.putString("token", tok);
  }
  pass = p.getString("appass", "");
  if (pass.length() < 12) {
    char t[17];
    randomHex(t, 8);
    pass = t;
    p.putString("appass", pass);
  }
  p.end();
  std::strncpy(g_token, tok.c_str(), sizeof g_token - 1);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char s[16];
  std::snprintf(s, sizeof s, "Furrow-%02X%02X", mac[4], mac[5]);
  ssid = s;
}

// Constant-time comparison: the token check must not leak how many characters matched.
bool tokenEquals(const char* a, size_t n) {
  if (n != 32) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < 32; ++i) d |= static_cast<uint8_t>(a[i] ^ g_token[i]);
  return d == 0;
}

bool authorised(httpd_req_t* req) {
  char h[48];
  if (httpd_req_get_hdr_value_str(req, "Authorization", h, sizeof h) != ESP_OK) return false;
  return std::strncmp(h, "Bearer ", 7) == 0 && tokenEquals(h + 7, std::strlen(h + 7));
}

esp_err_t reply(httpd_req_t* req, const char* status, const char* json) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_sendstr(req, json);
}

// Minimal extraction of "key":"value" or "key":number from a flat JSON object (the command schema
// is flat by design). Returns false if the key is absent.
bool jsonField(const char* body, const char* key, char* out, size_t cap) {
  char pat[32];
  std::snprintf(pat, sizeof pat, "\"%s\"", key);
  const char* p = std::strstr(body, pat);
  if (!p) return false;
  p = std::strchr(p + std::strlen(pat), ':');
  if (!p) return false;
  ++p;
  while (*p == ' ') ++p;
  size_t n = 0;
  if (*p == '"') {
    ++p;
    while (*p && *p != '"' && n + 1 < cap) out[n++] = *p++;
  } else {
    while (*p && *p != ',' && *p != '}' && *p != ' ' && n + 1 < cap) out[n++] = *p++;
  }
  out[n] = 0;
  return true;
}

void handleCommand(const char* body, char* resp, size_t cap) {
  char tok[40], cmd[24], key[16], val[24];
  if (!jsonField(body, "token", tok, sizeof tok) || !tokenEquals(tok, std::strlen(tok))) {
    std::snprintf(resp, cap, "{\"ok\":false,\"error\":\"unauthorised\"}");
    return;
  }
  if (!jsonField(body, "cmd", cmd, sizeof cmd)) {
    std::snprintf(resp, cap, "{\"ok\":false,\"error\":\"no cmd\"}");
    return;
  }
  Command c = Command::None;
  if (!std::strcmp(cmd, "start")) c = Command::Start;
  else if (!std::strcmp(cmd, "pause")) c = Command::Pause;
  else if (!std::strcmp(cmd, "resume")) c = Command::Resume;
  else if (!std::strcmp(cmd, "abort")) c = Command::Abort;
  if (c != Command::None) {
    g.command = static_cast<uint8_t>(c);
    std::snprintf(resp, cap, "{\"ok\":true,\"cmd\":\"%s\"}", cmd);
    return;
  }
  if (!std::strcmp(cmd, "cal_capture") && jsonField(body, "key", key, sizeof key)) {
    // Capture the current raw sensor voltage into a calibration point. Only while not moving.
    if (g.mode.load() == static_cast<uint8_t>(furrow::Mode::Auto)) {
      std::snprintf(resp, cap, "{\"ok\":false,\"error\":\"busy\"}");
      return;
    }
    Calibration& k = calibration();
    const int was = readRawMv(3), ped = readRawMv(4);
    if (!std::strcmp(key, "wasL")) k.wasLeftMv = was;
    else if (!std::strcmp(key, "wasC")) k.wasCenterMv = was;
    else if (!std::strcmp(key, "wasR")) k.wasRightMv = was;
    else if (!std::strcmp(key, "pedR")) k.pedalRevMv = ped;
    else if (!std::strcmp(key, "pedN")) k.pedalNeutralMv = ped;
    else if (!std::strcmp(key, "pedF")) k.pedalFwdMv = ped;
    else {
      std::snprintf(resp, cap, "{\"ok\":false,\"error\":\"unknown key\"}");
      return;
    }
    calibrationSave();
    std::snprintf(resp, cap, "{\"ok\":true,\"key\":\"%s\",\"wasMv\":%d,\"pedalMv\":%d}", key, was, ped);
    return;
  }
  if (!std::strcmp(cmd, "reset_trip")) {
    actuatorsResetTrip();
    std::snprintf(resp, cap, "{\"ok\":true}");
    return;
  }
  (void)val;
  std::snprintf(resp, cap, "{\"ok\":false,\"error\":\"unknown cmd\"}");
}

esp_err_t wsHandler(httpd_req_t* req) {
  if (req->method == HTTP_GET) return ESP_OK;  // handshake only: telemetry starts after an authenticated subscribe
  httpd_ws_frame_t f = {};
  f.type = HTTPD_WS_TYPE_TEXT;
  if (httpd_ws_recv_frame(req, &f, 0) != ESP_OK || f.len == 0 || f.len > 512) return ESP_OK;
  char body[513];
  f.payload = reinterpret_cast<uint8_t*>(body);
  if (httpd_ws_recv_frame(req, &f, f.len) != ESP_OK) return ESP_OK;
  body[f.len] = 0;
  char resp[160];
  char cmd[24], tok[40];
  if (jsonField(body, "cmd", cmd, sizeof cmd) && !std::strcmp(cmd, "subscribe")) {
    // Telemetry needs the token too: the yard map and the machine's position are not public.
    if (jsonField(body, "token", tok, sizeof tok) && tokenEquals(tok, std::strlen(tok))) {
      const int fd = httpd_req_to_sockfd(req);
      bool added = false;
      portENTER_CRITICAL(&g_fdMux);
      for (int& s : g_wsFds) if (s == fd) added = true;
      for (int& s : g_wsFds)
        if (!added && s < 0) {
          s = fd;
          added = true;
        }
      portEXIT_CRITICAL(&g_fdMux);
      std::snprintf(resp, sizeof resp, added ? "{\"ok\":true,\"cmd\":\"subscribe\"}" : "{\"ok\":false,\"error\":\"full\"}");
    } else {
      std::snprintf(resp, sizeof resp, "{\"ok\":false,\"error\":\"unauthorised\"}");
    }
  } else {
    handleCommand(body, resp, sizeof resp);
  }
  httpd_ws_frame_t r = {};
  r.type = HTTPD_WS_TYPE_TEXT;
  r.payload = reinterpret_cast<uint8_t*>(resp);
  r.len = std::strlen(resp);
  return httpd_ws_send_frame(req, &r);
}

esp_err_t statusHandler(httpd_req_t* req) {
  char buf[200];
  std::snprintf(buf, sizeof buf, "{\"name\":\"furrow\",\"fw\":\"%s\",\"mode\":%u,\"mission\":%s,\"ota\":%s}",
                FURROW_FW_VERSION, g.mode.load(), g.missionLoaded ? "true" : "false",
                kOtaPublicKeyProvisioned ? "true" : "false");
  return reply(req, "200 OK", buf);
}

esp_err_t missionHandler(httpd_req_t* req) {
  if (!authorised(req)) return reply(req, "401 Unauthorized", "{\"ok\":false,\"error\":\"unauthorised\"}");
  if (req->content_len < 48 || req->content_len > 4 * 1024 * 1024)
    return reply(req, "413 Payload Too Large", "{\"ok\":false,\"error\":\"size\"}");
  std::vector<uint8_t> body(req->content_len);
  size_t got = 0;
  while (got < body.size()) {
    const int r = httpd_req_recv(req, reinterpret_cast<char*>(body.data()) + got, body.size() - got);
    if (r <= 0) return reply(req, "400 Bad Request", "{\"ok\":false,\"error\":\"recv\"}");
    got += static_cast<size_t>(r);
  }
  auto* m = new furrow::Mission;
  std::string err;
  if (!furrow::decodeMission(body.data(), body.size(), *m, &err)) {
    delete m;
    char buf[120];
    std::snprintf(buf, sizeof buf, "{\"ok\":false,\"error\":\"%s\"}", err.c_str());
    return reply(req, "422 Unprocessable Entity", buf);
  }
  g.originLat = m->origin.latDeg;
  g.originLon = m->origin.lonDeg;
  g.originH = m->origin.h;
  g.originSet = true;
  g.originVersion.fetch_add(1);
  char buf[120];
  std::snprintf(buf, sizeof buf, "{\"ok\":true,\"points\":%u,\"length_m\":%.1f}", unsigned(m->path.size()),
                m->path.length());
  delete g.pendingMission.exchange(m);
  return reply(req, "200 OK", buf);
}

// OTA: stream the image into the next OTA slot while hashing it (PSA SHA-256); switch the boot slot
// only if the ECDSA P-256 signature (raw r||s, 64 bytes) over the hash verifies against the public
// key compiled in (uncompressed point, 65 bytes).
esp_err_t otaHandler(httpd_req_t* req) {
  if (!authorised(req)) return reply(req, "401 Unauthorized", "{\"ok\":false,\"error\":\"unauthorised\"}");
  if (!kOtaPublicKeyProvisioned) return reply(req, "503 Service Unavailable", "{\"ok\":false,\"error\":\"no signing key provisioned\"}");
  if (g.mode.load() == static_cast<uint8_t>(furrow::Mode::Auto) || g.reqMotion)
    return reply(req, "409 Conflict", "{\"ok\":false,\"error\":\"machine busy\"}");
  char sigHex[136];
  if (httpd_req_get_hdr_value_str(req, "X-Furrow-Signature", sigHex, sizeof sigHex) != ESP_OK || std::strlen(sigHex) != 128)
    return reply(req, "400 Bad Request", "{\"ok\":false,\"error\":\"signature must be 64 bytes hex\"}");
  uint8_t sig[64];
  for (size_t i = 0; i < 64; ++i) {
    unsigned v;
    if (std::sscanf(sigHex + 2 * i, "%2x", &v) != 1) return reply(req, "400 Bad Request", "{\"ok\":false}");
    sig[i] = static_cast<uint8_t>(v);
  }
  if (psa_crypto_init() != PSA_SUCCESS) return reply(req, "500 Internal Server Error", "{\"ok\":false,\"error\":\"crypto\"}");
  const esp_partition_t* part = esp_ota_get_next_update_partition(nullptr);
  esp_ota_handle_t h;
  if (!part || esp_ota_begin(part, OTA_SIZE_UNKNOWN, &h) != ESP_OK)
    return reply(req, "500 Internal Server Error", "{\"ok\":false,\"error\":\"ota begin\"}");
  psa_hash_operation_t op = PSA_HASH_OPERATION_INIT;
  psa_hash_setup(&op, PSA_ALG_SHA_256);
  char buf[2048];
  size_t left = req->content_len;
  while (left > 0) {
    const int r = httpd_req_recv(req, buf, std::min(left, sizeof buf));
    if (r <= 0 || esp_ota_write(h, buf, static_cast<size_t>(r)) != ESP_OK) {
      psa_hash_abort(&op);
      esp_ota_abort(h);
      return reply(req, "400 Bad Request", "{\"ok\":false,\"error\":\"write\"}");
    }
    psa_hash_update(&op, reinterpret_cast<uint8_t*>(buf), static_cast<size_t>(r));
    left -= static_cast<size_t>(r);
  }
  uint8_t hash[32];
  size_t hashLen = 0;
  bool ok = psa_hash_finish(&op, hash, sizeof hash, &hashLen) == PSA_SUCCESS && hashLen == 32;
  if (ok) {
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attr, 256);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_VERIFY_HASH);
    psa_set_key_algorithm(&attr, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    psa_key_id_t key = 0;
    ok = psa_import_key(&attr, kOtaPublicKey, sizeof kOtaPublicKey, &key) == PSA_SUCCESS &&
         psa_verify_hash(key, PSA_ALG_ECDSA(PSA_ALG_SHA_256), hash, 32, sig, 64) == PSA_SUCCESS;
    psa_destroy_key(key);
  }
  if (!ok) {
    esp_ota_abort(h);
    return reply(req, "403 Forbidden", "{\"ok\":false,\"error\":\"signature invalid\"}");
  }
  if (esp_ota_end(h) != ESP_OK || esp_ota_set_boot_partition(part) != ESP_OK)
    return reply(req, "500 Internal Server Error", "{\"ok\":false,\"error\":\"image rejected\"}");
  reply(req, "200 OK", "{\"ok\":true,\"rebooting\":true}");
  vTaskDelay(pdMS_TO_TICKS(500));
  esp_restart();
  return ESP_OK;
}

void netTask(void*) {
  char json[1024];
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(100));
    Telemetry t;
    if (!g.telemetry.take(t)) continue;
    const auto& o = t.out;
    const auto& s = t.safety.msg;
    const int n = std::snprintf(
        json, sizeof json,
        "{\"t\":%.2f,\"mode\":%u,\"pause\":%u,\"fault\":%u,\"e\":%.3f,\"n\":%.3f,\"psi\":%.4f,\"sigma\":%.3f,"
        "\"v\":%.2f,\"steer\":%.3f,\"pedal\":%.3f,\"xte\":%.3f,\"progress\":%.1f,\"length\":%.1f,"
        "\"fenceD\":%.2f,\"fenceP\":%.2e,\"blades\":%s,\"gnss\":{\"fix\":%u,\"sats\":%u,\"sigma\":%.3f},"
        "\"safety\":{\"ok\":%s,\"state\":%u,\"causes\":%u,\"outputs\":%u,\"supply_mv\":%u,\"tilt_cdeg\":%d,"
        "\"remote_age_ms\":%u},\"rtcm_age_ms\":%u,\"loop_us\":%.0f,\"loop_max_us\":%.0f,\"target\":[%.2f,%.2f]}",
        t.t, unsigned(o.mode), o.pause, o.fault, t.pose.p.x, t.pose.p.y, t.pose.heading, t.sigma, t.speed,
        t.wheelAngle, t.pedalPos, o.xte, o.progress, t.pathLength, o.fenceDistance, o.fencePOut,
        o.reqBlades ? "true" : "false", unsigned(t.gnssFix), unsigned(t.gnssSats), t.gnssSigma,
        t.safety.valid ? "true" : "false", s.state, s.causes, s.outputs, s.supply_mv, s.tilt_cdeg,
        s.remote_age_ms, unsigned(correctionAgeMs() > 999999u ? 999999u : correctionAgeMs()), t.loopUs, t.loopMaxUs, o.target.x, o.target.y);
    if (n <= 0 || n >= int(sizeof json)) continue;
    httpd_ws_frame_t f = {};
    f.type = HTTPD_WS_TYPE_TEXT;
    f.payload = reinterpret_cast<uint8_t*>(json);
    f.len = static_cast<size_t>(n);
    for (int& fd : g_wsFds) {
      if (fd < 0) continue;
      if (httpd_ws_get_fd_info(g_server, fd) != HTTPD_WS_CLIENT_WEBSOCKET ||
          httpd_ws_send_frame_async(g_server, fd, &f) != ESP_OK) {
        portENTER_CRITICAL(&g_fdMux);
        fd = -1;
        portEXIT_CRITICAL(&g_fdMux);
      }
    }
  }
}

}  // namespace

void startNetwork() {
  String ssid, pass;
  loadOrCreateSecrets(ssid, pass);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid.c_str(), pass.c_str(), 6, 0, 2);  // WPA2, channel 6, max 2 stations
  Serial.printf("furrow: AP %s  password %s  token %s\n", ssid.c_str(), pass.c_str(), g_token);
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.core_id = 0;
  cfg.stack_size = 8192;
  cfg.max_uri_handlers = 8;
  if (httpd_start(&g_server, &cfg) != ESP_OK) return;
  httpd_uri_t ws = {};
  ws.uri = "/ws";
  ws.method = HTTP_GET;
  ws.handler = wsHandler;
  ws.is_websocket = true;
  httpd_register_uri_handler(g_server, &ws);
  httpd_uri_t st = {"/status", HTTP_GET, statusHandler, nullptr};
  httpd_register_uri_handler(g_server, &st);
  httpd_uri_t mi = {"/mission", HTTP_POST, missionHandler, nullptr};
  httpd_register_uri_handler(g_server, &mi);
  httpd_uri_t ota = {"/ota", HTTP_POST, otaHandler, nullptr};
  httpd_register_uri_handler(g_server, &ota);
  xTaskCreatePinnedToCore(netTask, "net", 6144, nullptr, 5, nullptr, 0);
}

}  // namespace fw
