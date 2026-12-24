# RTK base station (FBS-1)

RTK positioning needs corrections from a receiver at a known, fixed point. The Furrow base
station is that receiver plus a radio link to the kit.

| Part | Choice | Where |
|---|---|---|
| Receiver | Unicore UM980 (single antenna is enough for a base) or UM982 on a carrier board | GNSS connector, 5 V UART |
| Antenna | Multiband survey antenna on a mast or roof, clear sky view | |
| Controller | ESP32-S3-WROOM-1U with an external 2.4 GHz antenna | `hardware/base-station/furrow_base.py` |
| Power | USB-C 5 V | |
| Firmware | `firmware/base-esp32s3` | |
| Link | Signed RTCM over ESP-NOW (ADR 0011) | `core/src/rtcm.cpp` |

## Set up

1. Mount the antenna where it will never move, with open sky above 10 degrees elevation and away
   from walls and metal roofs (multipath).
2. Pair: `python3 tools/pair.py --base`, then build and flash `firmware/app-esp32s3` and
   `firmware/base-esp32s3`. Without pairing, the kit ignores all corrections.
3. Power the base. The LED blinks while it surveys in its own position (120 s by default) and
   stays on once it is broadcasting.
4. For repeatable work, fix the position: survey the antenna once (long survey-in, or a
   surveyed point) and send it over USB: `fixed <lat> <lon> <height>`. `survey` returns to survey-in.
   A survey-in position is only good to about a metre in absolute terms; the lawn map and the
   machine stay consistent with each other as long as the base position does not change.
5. In the ops console, check the correction age (`rtcm_age_ms` in telemetry) stays under 2 s and
   the fix reaches "RTK fixed".

## Messages

Station position (1006) and antenna (1033) every 10 s; MSM4 observations for GPS (1074),
GLONASS (1084), Galileo (1094) and BeiDou (1124) every second. Receiver commands follow the
Unicore command set and must be checked against the manual for the module's firmware version.

## Important

If the base moves or its fixed position changes, every saved lawn map shifts with it. Re-map
the boundary (or re-enter the old fixed position) before mowing.
