# Status

Updated 2026-12-24. Furrow is **simulated and bench-designed**. Nothing has run on grass yet.

| Area | State | Evidence |
|---|---|---|
| Core: EKF, planner, trackers | Done, tested | 12 host test suites; Monte Carlo in `results/` |
| Simulator and WebAssembly build | Done | CI parity check, website |
| Safety supervisor firmware (STM32G071) | Builds, model-checked | 8,952 B image; 39,134 states, 0 violations, both hold-to-run modes |
| Remote firmware | Builds | 6,096 B image |
| Application firmware (ESP32-S3) | Builds (1.10 MB) | PlatformIO, local and CI; telemetry needs the access token |
| RTK base station | Circuit ERC clean, firmware builds, link tested on host | `hardware/base-station`, `firmware/base-esp32s3`, `tests/test_rtcm.cpp` |
| Main board and remote circuits | Netlists, ERC clean | `hardware/` |
| PCB layout | Not started | Needs KiCad on the build machine |
| Mechanical CAD | 7 parts, STEP and SVG exported, hand checks | `cad/`; dimensions marked MEASURE |
| Enclosures (main, remote, base) | Not started | Off-the-shelf IP65 boxes assumed in the cost model |
| HIL bench | Harness done; passes in process (7 of 7) | `sim/hil/`, `docs/hil-bench.md`, `results/hil-virtual.json` |
| Ground station | Logger done (WebSocket to SQLite, CSV export) | `ground/`; direct WebSocket instead of the planned MQTT broker, one fewer service |
| Ops console | Done (simulator mode); kit mode and calibration untested on hardware | `site/ops/` |
| Safety case | Written | `docs/safety/`, ADRs in `docs/adr/` |
| Validation report and dataset | Done (simulation) | `docs/validation/`, `data/` |
| Paper, datasheet, poster, deck | Done | `docs/pdf/` |
| Business drafts | Done; prices are proposals, no customers | `business/` |
| Field tests | Not started | |

## Next, in order

1. Lay out and order the main board; bench-test the stop chain (latch release time, switch test).
2. Measure the D170: steering torque, lock-to-lock, pedal force, offsets. Update `cad/` and the profile.
3. Run the HIL bench on the real supervisor (`furrow-hil --serial`), then put the ESP32 firmware in the loop.
4. Retune the EKF float covariance and re-run the validation report.
5. First field runs at walking speed with the e-stop in hand; publish stop distances.
6. Raise the CCF score from 55 to 65 for PL d.

## Known gaps

- PL d not claimed (CCF 55 of 65).
- Secure boot and anti-rollback not enabled.
- EKF overconfident in RTK float under canopy (NEES 4.75 vs 2); retune float covariance.
- 37.5% double-cut fraction; headland-aware pass ordering not yet tried.
- Body corners pass up to 0.66 m beyond the lawn edge in turns; the keep-in fence must allow for it.
- "Within sight" is an operating rule, not enforced; an RSSI range limit is an open item (ADR 0012).
- Teach-drive mapping (record the boundary by driving) is not built; lawns are drawn in the console.
- Prices in `business/` are partly estimates; see `business/cost-down.md` for what each needs.
