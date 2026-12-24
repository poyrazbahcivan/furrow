# Status

Updated 2026-12-24. Furrow is **simulated and bench-designed**. Nothing has run on grass yet.

| Area | State | Evidence |
|---|---|---|
| Core: EKF, planner, trackers | Done, tested | 11 host test suites; Monte Carlo in `results/` |
| Simulator and WebAssembly build | Done | CI parity check, website |
| Safety supervisor firmware (STM32G071) | Builds, model-checked | 8,952 B image; 39,134 states, 0 violations |
| Remote firmware | Builds | 6,096 B image |
| Application firmware (ESP32-S3) | Builds (1.10 MB) | PlatformIO, local and CI |
| RTK base station | Circuit ERC clean, firmware builds, link tested on host | `hardware/base-station`, `firmware/base-esp32s3`, `tests/test_rtcm.cpp` |
| Main board and remote circuits | Netlists, ERC clean | `hardware/` |
| PCB layout | Not started | Needs KiCad on the build machine |
| Mechanical CAD | Parametric sources | `cad/` |
| Safety case | Written | `docs/safety/` |
| Ops console | Done (simulator mode); kit mode untested on hardware | `site/ops/` |
| Field tests | Not started | |

## Next, in order

1. Lay out and order the main board; bench-test the stop chain (latch release time, switch test).
2. Measure the D170: steering torque, lock-to-lock, pedal force, offsets.
3. Run the hardware-in-the-loop bench on the real supervisor (`furrow-hil --serial`, passes in virtual mode), then put the ESP32 firmware in the loop.
4. First field runs at walking speed with the e-stop in hand; publish stop distances.
5. Raise the CCF score from 55 to 65 for PL d.

## Known gaps

- PL d not claimed (CCF 55 of 65).
- Secure boot and anti-rollback not enabled.
- EKF overconfident in RTK float under canopy (NEES 4.75 vs 2); retune float covariance.
- 37.5% double-cut fraction; headland-aware pass ordering not yet tried.
- Prices in `business/` are partly estimates.
