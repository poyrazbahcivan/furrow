// Furrow application firmware entry point.
#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>

#include "drivers.hpp"
#include "tasks.hpp"

void setup() {
  Serial.begin(115200);
  fw::calibrationLoad();
  fw::actuatorsInit();  // bridges inhibited before anything else runs
  const bool imu = fw::imuInit();
  const bool odo = fw::odomInit(fw::calibration().toothPitchM);
  Serial.printf("furrow: imu %s, odometry %s\n", imu ? "ok" : "FAIL", odo ? "ok" : "FAIL");
  esp_task_wdt_config_t wdt = {};
  wdt.timeout_ms = 200;
  wdt.idle_core_mask = 0;
  wdt.trigger_panic = true;
  esp_task_wdt_reconfigure(&wdt);
  fw::startTasks();
  fw::startNetwork();
  fw::startCorrections();
  // Reaching here with tasks running counts as a good boot for rollback purposes.
  esp_ota_mark_app_valid_cancel_rollback();
}

void loop() { vTaskDelete(nullptr); }
