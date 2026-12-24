# Furrow: master plan

Furrow is the rebuild of **Resurrected Rover** (2024): a retrofit kit that turns an existing riding
lawn tractor (reference vehicle: Poyraz's John Deere D170) into a supervised autonomous mower.
This file is the single plan. Status of each item lives in `docs/STATUS.md`.

Name: *furrow* is the straight line a plough cuts. The product's visible output is a lawn of straight,
evenly spaced passes, and the brand uses that stripe as its one motif. "Resurrected Rover" stays as the
origin story (version 0).

Positioning in one line: **the open, safety-first autonomy kit for the riding mower you already own.**

---

## 1. Audit of version 0 (what was wrong, measured or derived)

| # | v0 design | Problem (why it fails) | v1 fix |
|---|---|---|---|
| 1 | 2-channel relays switch actuators | Bang-bang only: no proportional control, so the "PID" could not actually command effort. Relay contacts arc and wear, no flyback control | Smart half-bridges (PWM, 20 kHz) with current sense; closed-loop position servo |
| 2 | 14 mm/s linear actuator on steering spindle | Full lock-to-lock takes ~11 s. Steering bandwidth well under 0.2 Hz, so path tracking at 1-2 m/s oscillates or cuts corners (phase lag). Also loads the spindle off-axis | Column-drive steering motor (worm gear + encoder) like agricultural autosteer kits: ~1.5 s lock-to-lock, wheel still drivable by hand |
| 3 | Non-backdrivable actuator holds the hydrostatic pedal | On power or controller loss the pedal stays pressed: the machine keeps driving. This is the single worst hazard in v0 | Pedal linkage through a **fail-safe electromagnetic release**: de-energised = released, the factory return spring brings the hydro to neutral (hydrostatic braking). Safety chain cuts it |
| 4 | NEO-6M GPS (~2.5 m CEP) | Cannot keep 5 cm pass overlap; geofence at 2 m accuracy either triggers falsely or lets the machine leave the lawn | RTK GNSS (Unicore UM980/UM982, cm-level fix) with a home base station or NTRIP |
| 5 | BNO055 magnetometer heading | Steel frame, engine and alternator bias the compass by tens of degrees, varying with RPM | Dual-antenna GNSS heading (UM982) or GNSS course + gyro, fused in an EKF; magnetometer not used |
| 6 | "Kalman filter at 50-100 Hz" with 1 Hz GPS, no odometry | Between fixes the state is dead-reckoned from a noisy IMU only; drift is unbounded and the filter was never validated | Error-state EKF: IMU propagation, wheel odometry, RTK position + heading updates, gated by NIS; validated with NEES/NIS consistency in Monte Carlo |
| 7 | Safety lives in Wi-Fi firmware on the same ESP32 | A hung task, crashed radio stack or brown-out removes the safety function together with the fault | Independent safety MCU (STM32G0) + hardware dual-channel stop chain, designed toward ISO 13849 Category 3 / PL d: e-stop, wireless dead-man heartbeat, bumper, tilt, watchdog. Application MCU can request motion but can never override a stop |
| 8 | Hard geofence on raw position | No notion of uncertainty | Probabilistic geofence: stop when P(outside) exceeds a threshold, using the EKF covariance; speed scales with distance to boundary |
| 9 | Perfboard + terminal strips | Vibration fatigue, no ingress protection, not reproducible | Custom 4-layer PCB, IP65 enclosure, sealed automotive connectors, conformal coat |
| 10 | Capacitors as the only power conditioning | No protection against load dump, reverse battery, cranking dips (ISO 16750-2) | TVS load-dump clamp, ideal-diode reverse protection, eFuse, wide-input bucks, hold-up for orderly shutdown |
| 11 | ESP32-CAM MJPEG as future "AI" | Too weak for reliable obstacle detection, fails in low light | Primary obstacle sensing that does not depend on ML: 60 GHz mmWave radar + bumper; camera module optional and advisory |
| 12 | Wi-Fi only | Yard range and interference: a lost link meant lost control | LoRa (915 MHz) for dead-man e-stop and telemetry; Wi-Fi for bulk data |
| 13 | Unsigned OTA over Wi-Fi | Anyone on the LAN could flash a moving machine | Signed images (ECDSA), ESP-IDF anti-rollback, OTA only while parked with blades off |
| 14 | Boustrophedon ignoring turn radius | A lawn tractor cannot pivot; zigzags with 180° in-place turns are not drivable | Coverage planner with headland passes and curvature-bounded turns (Dubins / bulb turns), sweep direction optimised for fewest turns |
| 15 | Implied full autonomy (start engine etc.) | Starting, choke and refuelling are not safely automatable on a retrofit | Clear scope: operator starts the engine and arms the kit; kit drives, cuts, and stops. Supervised autonomy (SAE-style "operator within line of sight" with dead-man remote) |
| 16 | No evidence | Claims were not testable | SIL tests, Monte Carlo, HIL bench, field test protocol with pass/fail metrics |

---

## 2. Five competitors, five strengths each, and how Furrow adopts each

### A. John Deere Autonomy (Next-Gen Perception retrofit kits for 8R/9R tractors)
| Strength | Furrow integration |
|---|---|
| Sells autonomy as a **retrofit kit** for machines customers already own | Core product is a retrofit kit; mower compatibility matrix + bracket families |
| 360° perception with redundant overlapping sensors | Overlapping sensor fields: forward radar + side radar + bumper; perception coverage diagram in docs |
| Rugged, dedicated compute (VPU) built for vibration and weather | IP65 enclosure, vibration-rated connectors, automotive power front end, thermal design |
| Builds on proven guidance (AutoTrac, AutoPath) instead of reinventing | Layered stack: mature RTK GNSS + proven controllers (pure pursuit / Stanley, compared quantitatively) |
| Remote supervision from a phone (Operations Center Mobile) | Field app: live map, stop, resume, alerts, from phone |

### B. Greenzie (autonomy software on commercial mowers)
| Strength | Furrow integration |
|---|---|
| **Teach by driving**: operator mows the perimeter once, robot fills the interior | "Teach drive": record the boundary by driving it manually; boundary smoothing + simplification |
| Saved perimeters reused every week | Site library: saved lawns, zones, no-go areas, per-zone patterns |
| Works across many OEM platforms | Hardware abstraction layer: vehicle profile files (D170, generic hydro tractor, ZTR) |
| Obstacle response while keeping the saved plan | Local replanning: stop or detour around a new obstacle, then rejoin the pass |
| Proof in public numbers (autonomous miles) | Public, real telemetry counters and an open dataset; never invented numbers |

### C. Scythe M.52 (commercial autonomous mower, acquired by ASI in 2026)
| Strength | Furrow integration |
|---|---|
| Safety-first perception with 360° obstacle detection | Independent safety MCU, dual-channel stop chain, safety case document |
| **Usage-based pricing** (billed per acre) lowers upfront cost | Pricing experiment: kit purchase vs. per-season subscription for software features |
| Logged camera data for every job (accountability) | Mission logs: every run produces a coverage map and event log (stops, faults) |
| Can be driven manually or autonomously, same machine | Manual override at all times: operator takes the wheel or pedal and the kit yields (torque detection on steering) |
| Fleet operations for crews | Multi-mower fleet view in the ground station (one crew, many machines) |

### D. Mammotion LUBA 3 (consumer RTK + LiDAR + vision robot mower)
| Strength | Furrow integration |
|---|---|
| Wire-free RTK with cm-level positioning | RTK GNSS core; open-hardware base station so no subscription is needed |
| App-based map editing: no-go zones, channels between areas | Map editor in the field app: zones, no-go, transit channels, keep-outs |
| Sensor fusion so it does not get lost under trees | EKF fusing RTK, IMU, wheel odometry; graceful degradation (float/no-fix) with speed limits and stop |
| Over-the-air updates add features | Signed OTA with rollback; changelog surfaced in app |
| Polished consumer product design | Industrial design for the enclosure, remote, and install experience; documented install in under 2 hours (target, to be measured) |

### E. OpenMower (open-source RTK upgrade for cheap robot mowers)
| Strength | Furrow integration |
|---|---|
| Fully open hardware + firmware, so people trust and extend it | Open source: CERN-OHL-S hardware, MPL-2.0/MIT firmware, docs |
| Modular boards (mainboard + motor controllers + GPS module) | Modular electronics: main controller, remote, base station, actuator modules |
| Strong community (Discord, forks, contributed hardware) | Contributor guide, vehicle-profile contributions, compatibility reports |
| Upgrades hardware people already own instead of selling a new robot | Same thesis, for the much larger fleet of riding mowers |
| Simulation and ROS tooling for development | Browser simulator running the real firmware code (WebAssembly), SIL test suite |

Adjacent players checked: MacBOT (commercial retrofit, RTK, claims ~1 inch), Grau (radar-based retrofit autopilot),
ArduPilot/ArduRover mower builds, an open ZTR retrofit project on GitHub (~$1.6-1.8k parts). Furrow's gap:
**lawn tractors with hydrostatic pedals and steering wheels** (the most common US riding mower type), an
independent safety supervisor, and a low-cost ESP32-class stack with rigorous evidence.

---

## 3. Twenty-five resume levers (what makes this a star project for an ECE student)

1. Custom 4-layer mixed-signal PCB (power, motor drive, MCU, RF) designed in KiCad, ERC/DRC clean, fab-ready.
2. Automotive-grade 12 V power front end (load dump, reverse polarity, eFuse) with calculations.
3. Dual-MCU architecture with an independent safety supervisor (separation of concerns, fail-safe design).
4. Safety engineering: HARA, FMEA, fault tree, ISO 13849 Category 3 / PL d estimate.
5. Real-time firmware on FreeRTOS (ESP-IDF) with task timing budget and measured jitter.
6. Bare-metal safety firmware (STM32) with exhaustively tested state machine.
7. Error-state EKF for GNSS/IMU/odometry fusion with observability and NEES/NIS consistency evidence.
8. Control design: system identification of actuators, PID with anti-windup, pure pursuit vs Stanley comparison with numbers.
9. Coverage path planning with curvature-bounded turns (computational geometry).
10. A physics simulator (bicycle model with slip, hydrostatic drive lag, sensor error models) validated against measured parameters where available.
11. **Same C++ core runs on the MCU, on the host test suite, and in the browser** (WebAssembly): software-in-the-loop.
12. Monte Carlo validation (thousands of runs) with confidence intervals on coverage and safety metrics.
13. Hardware-in-the-loop bench design: real firmware against simulated vehicle over UART.
14. RF/communications: LoRa dead-man link budget, latency measurement method.
15. RTK GNSS base station + NTRIP (open hardware).
16. Security: signed OTA, secure boot plan, threat model.
17. Mechanical design: parametric CAD (brackets, enclosure, column motor mount) with FEA-style hand checks.
18. Full-stack ground station: MQTT, time-series storage, live web map.
19. CI for hardware and firmware: builds, tests, ERC/DRC, CAD exports on every commit.
20. Technical paper (IEEE format) with real results.
21. Product thinking: BOM at volume, unit economics, compatibility research.
22. Sustainability angle with numbers: extends life of existing machines rather than new robot purchase.
23. Professional documentation: install guide, datasheet, ADRs.
24. A public, interactive website where reviewers can run the system themselves.
25. Origin story with honest iteration: v0 (2024, high school) to v1 (CMU), each failure documented and fixed.

## 4. Twenty ways to reach the right audience and make money

1. Hackaday.io project log series (engineering audience, Hackaday blog pickup).
2. Hackaday Prize entry (theme-dependent).
3. r/robotics, r/embedded, r/lawncare, r/homestead, r/esp32 posts with the browser sim link.
4. Show HN with the in-browser simulator as the hook.
5. YouTube build series + one 60-second short per milestone (stripes timelapse from the sim and the field).
6. TikTok/Reels: "old mower drives itself" format, real footage only.
7. Crowd Supply campaign (open-hardware native audience, handles fulfilment).
8. Tindie for the boards (main controller, base station) as standalone products.
9. GitHub as a funnel: polished README, demo GIF, releases, sponsor button.
10. GitHub Sponsors / Open Collective for the open firmware.
11. Landscaping trade outreach (B2B pilots with small crews; NALP audience).
12. Agricultural maker communities (AgOpenGPS forum, homesteaders with large lots).
13. Partnerships with RTK vendors (ArduSimple, SparkFun) for featured-project slots.
14. CMU channels: Swartz Center for Entrepreneurship, Project Olympus, Robotics Club, Meeting of the Minds poster.
15. Grants and competitions: CMU startup competitions, NSF I-Corps (customer discovery), sustainability grants.
16. SEO content: "autonomous riding mower conversion", per-model install guides (D170, D130, X300).
17. Email list from the site waitlist; monthly build updates.
18. Press kit for robotics media (The Robot Report, Electrek, Hackster.io) with real photos and numbers.
19. Install-day workshops / makerspace demos (local, high trust).
20. Referral credits for owners who submit compatibility reports for new mower models.

## 5. Ten monetization ideas
1. Complete retrofit kit (hardware + brackets + harness), tiered: Core and Pro (dual-antenna, radar).
2. Electronics-only kit for makers (boards + firmware, bring your own actuators).
3. RTK base station sold separately (also useful for other robots and surveying hobbyists).
4. Software subscription for optional cloud features (remote fleet view, scheduling, reports); local use always free.
5. Professional install service (local, then certified installers).
6. B2B pilot program for small landscaping crews (per-acre pricing).
7. OEM / dealer licensing of the vehicle-profile + safety supervisor stack.
8. Per-model bracket packs (3D-printable files free, machined aluminium packs paid).
9. Education kit: scaled-down rover version for robotics courses using the same firmware.
10. Sponsorships / affiliate (RTK modules, actuators) and the open dataset for research labs.

## 6. Ten monetization deliverables (built in this repo)
1. Pricing and unit-economics model (`business/unit-economics.py` + report) with BOM costs at 1/100/1000.
2. Kit configurator and waitlist page on the site (no payments until Poyraz approves).
3. Crowd Supply campaign draft (page copy, reward tiers, timeline, risks).
4. B2B landscaper pilot proposal (one-pager PDF + per-acre pricing sheet).
5. OEM licensing one-pager.
6. Tindie listing drafts for main board and base station.
7. Install-service offer sheet + checklist.
8. Customer-discovery interview script + survey (I-Corps style) and tracking sheet.
9. Launch plan: channel calendar for the 20 reach methods, with copy drafts.
10. Grant/competition application drafts (CMU + sustainability), filled with real project facts.

## 7. Twenty additional deliverables (beyond hardware, firmware, product design and website)
1. **Browser simulator** (WebAssembly build of the real C++ core): draw a lawn, watch it plan and mow.
2. **Technical paper** (IEEE two-column PDF): architecture, estimation, control, safety, results.
3. **Safety case**: HARA, FMEA, fault tree, PL estimate, verification matrix.
4. **Monte Carlo validation report** with plots and confidence intervals.
5. **HIL bench**: firmware talks to the simulator over UART; harness code + wiring.
6. **Ground station** (MQTT + storage + web map) for live runs and logs.
7. **Field app** (PWA): teach-drive, map editor, start/stop, live status.
8. **RTK base station** (board + firmware + enclosure).
9. **Dead-man wireless remote** (board + firmware + enclosure).
10. **Mower compatibility matrix** and vehicle-profile format.
11. **Installation guide** (illustrated, step by step, with torque values and checks).
12. **Product datasheet** (2-page PDF).
13. **Open dataset + EKF benchmark** (sim-generated now, field data slot later), with loader.
14. **Demo film** rendered from the simulator (and a shot list for real footage).
15. **GitHub showcase** (README, banner, CI badges, releases, CITATION.cff).
16. **CI pipeline** for firmware, core tests, sim regression, hardware ERC/DRC and CAD exports.
17. **Engineering decision records** (ADRs) for each major choice.
18. **Research poster** (A0/36x48 PDF) for symposia.
19. **Cost-down roadmap**: BOM at volume and design changes that cut cost.
20. **Pitch deck** (short, evidence per slide).

## 8. Architecture (v1)

```
            LoRa 915 MHz                 Wi-Fi / MQTT
 [Dead-man remote] ───────┐      ┌──────────── [Ground station: broker, planner, logs, web]
                          │      │
 [RTK base] ─ RTCM ─ LoRa/NTRIP  │
                          ▼      ▼
 ┌──────────────── Furrow main controller (4-layer PCB, IP65) ─────────────────┐
 │  ESP32-S3 (application)                 STM32G0 (safety supervisor)          │
 │  FreeRTOS: estimator 100 Hz,            bare-metal 1 kHz loop                │
 │  controller 50 Hz, planner follower,    e-stop ch.A/B, heartbeat, bumper,    │
 │  comms, logging                         tilt, watchdog of ESP32              │
 │        │  motion request (UART, CRC)        │ enables (dual channel)         │
 │        ▼                                    ▼                                │
 │  2x smart half-bridge pairs  ◄── gate enable ── SAFE relay chain ── PTO, ignition kill, pedal release │
 └──────────────────────────────────────────────────────────────────────────────┘
     │ steering column motor + encoder      │ pedal actuator + feedback + EM release
     │ wheel-speed hall sensors             │ radar, bumper, tilt, UM980/UM982 + IMU
```

Software layers: `core/` (portable C++17, no OS: estimator, controllers, planner, geofence, safety logic models),
`firmware/app` (ESP-IDF), `firmware/safety` (STM32 bare metal), `sim/` (C++ physics + harness; WASM build),
`ground/` (station), `site/` (website + simulator page), `hardware/` (KiCad, CAD, BOM), `docs/`.

## 9. Phases
1. Core library + simulator + tests (the evidence engine).
2. Firmware (app + safety), compiled in CI.
3. Hardware: schematics, PCB, BOM; mechanical CAD.
4. Safety case, validation report, paper.
5. Website with live simulator.
6. Ground station + field app.
7. Business and launch deliverables.
8. Final audit; publish nothing without Poyraz.

## 10. Honesty rules for this project
- No invented test results, customers, quotes or prices. Simulation results are labelled as simulation.
- Physical build is fabrication-ready files, BOM and procedures. Hardware is not "done" until Poyraz builds and measures it;
  every unmeasured number is marked *design target*.
- Safety: designed toward the standards cited, not certified. The site says so.
