# Tindie listings (drafts)

Prices are proposals. Margins use the model's 15% fee and 8% fulfilment assumptions; check
Tindie's current fees before listing.

## Furrow main controller board

ESP32-S3 navigation processor and STM32G071 safety supervisor on one 4-layer board. BMI088 IMU,
SX1262 LoRa for the dead-man remote, two BTS7004 high-side switches in series for the drive rail
(the second gated in hardware by the e-stop), four BTN8982 half-bridges for the steering motor and
pedal actuator. Open firmware.

Not included: RTK module, radar, motors, remote. Assembled and bench-tested on the HIL bench.

| | |
|---|---|
| Cost at 100 | $80 (parts from `unit-economics.md`, board and assembly estimated) |
| Price | $189 |
| Margin | 39% |

## FBS-1 RTK base station board

ESP32-S3 board that drives a Unicore GNSS module in base mode and broadcasts signed RTCM
corrections to the mower over ESP-NOW. USB-C power, JST-GH GNSS connector, external antenna
(-1U module). Survey-in or fixed position from the USB console.

Not included: GNSS module and antenna.

| | |
|---|---|
| Cost at 100 | $18 (estimate) |
| Price | $49 |
| Margin | 45% |
