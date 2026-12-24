<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/banner-dark.png">
  <img alt="Furrow: autonomy for the riding mower you already own" src="docs/img/banner-light.png">
</picture>

<p>
  <a href="site/">Website</a> ·
  <a href="site/ops/">Ops console</a> ·
  <a href="docs/safety/">Safety case</a> ·
  <a href="hardware/">Hardware</a> ·
  <a href="results/">Results</a> ·
  <a href="docs/pdf/furrow-paper.pdf">Paper</a> ·
  <a href="docs/pdf/datasheet.pdf">Datasheet</a>
</p>

[![ci](https://github.com/poyrazbahcivan/furrow/actions/workflows/ci.yml/badge.svg)](https://github.com/poyrazbahcivan/furrow/actions/workflows/ci.yml)
[![Licence: PolyForm Noncommercial](https://img.shields.io/badge/licence-PolyForm%20Noncommercial-0a7396)](LICENSE)
[![Safety model: 39,134 states checked](https://img.shields.io/badge/safety%20model-39%2C134%20states%20checked-157a3c)](docs/safety/)

Furrow is a retrofit kit that makes a hydrostatic lawn tractor mow on its own. It was first fitted to a John Deere D170.

It plans the lawn into straight passes the tractor can actually turn between, then follows them with dual-antenna RTK fused with an IMU and wheel odometry. A separate safety processor owns the stop chain, and the e-stop gates motion power in hardware, with no software in the path.

Everything here is simulated and bench-designed. Field runs come next and will be published the same way: the code that produced a number sits next to it.

<p align="center"><img src="docs/img/demo.gif" width="720" alt="The real Furrow core, compiled to WebAssembly, mowing the backyard scenario from start to finish"></p>

## Results

Backyard scenario, 849 m², 200 seeded Monte Carlo runs per tracker, each with its own sensor noise, wheel slip and tyre error ([`results/`](results/)).

| Measure | Pure pursuit (shipped) | Stanley (baseline) |
|---|---|---|
| Runs completed | 200 / 200 | 198 / 200 |
| Lawn cut, mean | 97.46% | 95.98% |
| Path tracking, RMS | 6.6 cm | 19.5 cm |
| Position error, RMS | 3.5 cm | 3.3 cm |
| Filter NEES, mean (ideal 2) | 2.06 | 2.53 |
| Mowing time, mean | 19 min 12 s | 24 min 22 s |
| Collisions | 0 | 0 |

Stop distance from 1.5 m/s, 100 runs per trigger:

| Trigger | Mean | 95th percentile | Worst |
|---|---|---|---|
| E-stop | 0.56 m | 0.86 m | 1.03 m |
| Remote link lost | 0.85 m | 1.24 m | 1.42 m |
| Navigation processor hang | 0.67 m | 1.00 m | 1.17 m |

The safety supervisor's C code is model-checked: 39,134 reachable states and 31 million transitions against 13 safety requirements, with no violations.

## What it looks like

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/home-dark.png">
  <img alt="The Furrow website with the live simulator" src="docs/img/home-light.png">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/img/ops-dark.png">
  <img alt="The ops console: machine state, controls, live values and the map" src="docs/img/ops-light.png">
</picture>

## How it works

```mermaid
flowchart LR
  remote["Handheld remote<br/>SX1262 LoRa, SipHash"] --> safety
  estop["E-stop<br/>two contacts"] --> safety
  estop --> gate["AND gate"]
  safety["Safety MCU<br/>STM32G071"] --> swA["Switch A<br/>BTS7004"]
  app["Navigation MCU<br/>ESP32-S3"] -- "requests B" --> gate
  gate --> swB["Switch B<br/>BTS7004"]
  swA --> swB --> motion["Steering motor<br/>pedal latch, clutch"]
  gnss["UM982 RTK<br/>dual antenna"] --> app
  imu["BMI088 IMU<br/>wheel ticks"] --> app
  radar["IWR6843 radar"] --> app
  bumper["Bumper, tilt"] --> safety
  console["Ops console<br/>PWA over Wi-Fi"] -. "plan, start, pause" .-> app
  base["RTK base station<br/>UM980, ESP32-S3"] -. "signed RTCM, ESP-NOW" .-> app
```

The same C++17 core (EKF, Dubins coverage planner, pure pursuit) runs on the ESP32-S3, in the native simulator and in the browser as WebAssembly. CI checks that the WebAssembly build plans the exact same path as the native one.

## Engineering highlights

- **Two stop channels, one of them without software.** The supervisor drives two high-side switches in series. The second switch's input passes through a 74LVC1G08 gate that the e-stop holds low, so the e-stop cuts motion power even if the supervisor hangs with its outputs stuck high. Before every arm it holds the second switch open while the first closes and checks the rail stays dead, so a welded switch is caught before the machine moves.
- **Fails to a stop.** With power gone the pedal latch releases and the factory spring returns the hydrostatic pedal to neutral; the seat relay drops so the engine's own kill circuit fires.
- **Authenticated heartbeat.** Remote frames carry SipHash-2-4 tags with counters and a flash-persisted epoch, so a replayed frame is rejected even after the supervisor restarts. Miss 300 ms and the machine stops.
- **Plans a tractor can drive.** Passes are joined with Dubins curves at the tractor's 1.2 m turning radius instead of zigzags a lawn tractor cannot turn.
- **A filter that is checked for honesty.** Mean NEES is 1.80 with RTK fixed against an ideal of 2. Under tree canopy it rises to 4.75, so float-mode noise is being retuned (see [validation report](docs/validation/report.md)).
- **A safety case, not a claim.** [HARA, requirements, FMEA, fault tree, PL estimate and threat model](docs/safety/), designed toward ISO 13849 category 3. Not certified.

<details>
<summary>What did not work, and what the work found</summary>

- **Overconfident under trees.** In RTK float under the canopy the filter's NEES averages 4.75 instead of 2: it claims more certainty than it has. The float measurement noise needs retuning before field use.
- **Double cutting is high.** 37.5% of the cut area is mowed twice, mostly where headland turns overlap the passes. The coverage is complete but the time cost is real; a headland-aware pass order is the next planner change to try.
- **Stanley did not finish 2 runs of 200**, and the worst stopped at 52% cut. Pure pursuit held the line three times tighter and finished every run, so it ships.
- **PL d is not yet earned.** The estimate gives MTTFd high and DCavg 82% (low), but the common-cause score is 55 against the 65 needed. It reaches PL d once the planned CCF measures are done ([`docs/safety/pl-estimate.md`](docs/safety/pl-estimate.md)).
- **Defects the safety work caught**, all fixed with tests: a single-processor common cause in the first stop chain, replay of remote frames after a supervisor restart, a flash page erase that could outlast the 20 ms watchdog, and a simulator that skipped the radio timeout and understated remote-loss stopping distance.
- **Version 0 (2024, Resurrected Rover)** held the pedal down with an actuator even with power off, ran safety on the same Wi-Fi chip as everything else and navigated with hobby GPS about two metres off. Furrow is that project rebuilt from first principles.

</details>

## Quick start

```sh
git clone https://github.com/poyrazbahcivan/furrow && cd furrow
cmake -S . -B build && cmake --build build -j
ctest --test-dir build --output-on-failure
./build/sim/furrow-sim sim/scenarios/backyard.json > run.json
python3 -m http.server -d site 8000   # then open http://127.0.0.1:8000
```

<details>
<summary>More: Monte Carlo, firmware, WebAssembly, hardware</summary>

```sh
./build/sim/furrow-montecarlo sim/scenarios/backyard.json 200 --threads 6 > summary.json
python3 -m venv .venv && .venv/bin/pip install ziglang skidl
make -C firmware/safety-stm32g0 && make -C firmware/remote     # STM32G071 images
sim/wasm/build.sh site/sim/furrow.wasm                          # browser build
(cd hardware/main-board && ../../.venv/bin/python furrow_main.py)   # netlist + BOM
python3 tools/pl_estimate.py                                    # ISO 13849 PL estimate
./build/sim/furrow-hil --virtual                                # HIL bench (--serial /dev/ttyUSB0 for a board)
python3 ground/furrow_logger.py selftest                        # ground station logger
.venv/bin/pip install cadquery && .venv/bin/python cad/furrow_cad.py   # STEP, STL, SVG
make -C docs/paper                                              # paper PDF (pdflatex)
```

```
core/        C++17 estimation, planning, control; safety logic in C
firmware/    ESP32-S3 application, STM32G071 supervisor, remote
hardware/    SKiDL netlists for the main board, remote and base station, BOM, pin maps
cad/         CadQuery parts (steering gear, brackets, mounts) and hand checks
sim/         physics simulator, Monte Carlo, scenarios, WebAssembly build
site/        website and the ops console (installable PWA)
docs/safety/ HARA, requirements, FMEA, fault tree, PL estimate, threat model
results/     Monte Carlo and HIL outputs behind every number above
ground/      telemetry logger (SQLite, CSV export)
docs/pdf/    paper, datasheet, poster
tests/       host tests, including the safety model checker
```

</details>

## Safety notice

Furrow moves a ride-on tractor with a spinning blade. It is a research and engineering project, designed toward ISO 13849 category 3 but not certified. Do not run it near people, pets or roads, and keep the e-stop in hand.

## Licence and citation

Furrow is source-available, not open source. Software, firmware, circuits, CAD and documents are free for personal, study, research and other noncommercial use under the [PolyForm Noncommercial License 1.0.0](LICENSE); the dataset is CC BY-NC 4.0. Any commercial use, including selling kits or boards built from these files, needs a commercial licence: open an issue titled "Commercial licence". The Furrow name and logo are not licensed. Use the "Cite this repository" button or [CITATION.cff](CITATION.cff). Security issues: see [SECURITY.md](SECURITY.md).

Furrow is an independent project by Poyraz Bahcivan, not affiliated with or endorsed by Deere & Company.
