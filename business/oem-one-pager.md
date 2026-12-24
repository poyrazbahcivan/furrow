# OEM and dealer licensing

Status: draft. No manufacturer or dealer has been approached.

## What Furrow licenses

1. **Safety supervisor.** STM32G0 firmware and reference circuit: dual-channel e-stop, bumper,
   dead-man remote with authenticated packets, heartbeat watchdog on the navigation processor,
   series drive switches with weld detection. C code, model-checked against 13 safety requirements
   (39,134 states, 0 violations).
2. **Vehicle profile format.** One JSON file per model: geometry, steering, pedal, limits, with a
   basis field ("spec", "measured", "target") on every value, so nothing unmeasured is mistaken
   for a fact.
3. **Navigation core.** C++17 planner (boustrophedon with headlands and no-go zones), EKF fusing
   dual-antenna RTK, IMU and wheel odometry, pure pursuit tracking. Runs on an ESP32-S3 and in the
   browser.

## Terms (proposal)

- Per-unit royalty for factory or dealer-fit kits, or a flat annual licence for a dealer network.
- Source access under a commercial licence alongside the open repository.
- Engineering support for one new vehicle profile per quarter.

## Stated limits

- Not certified. Designed toward ISO 13849 category 3, PL d; common-cause score 55 of the 65
  needed, so PL d is not claimed.
- Validated in simulation; field validation on a John Deere D170 is the next step.
- The licensee owns certification for its product.
