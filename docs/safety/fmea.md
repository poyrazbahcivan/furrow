# FMEA: stop chain and actuators

Scope: every element between an operator's stop action and the machine stopping. Ratings run 1 to
10: S is severity, O is occurrence (design-stage estimate) and D is detection (1 means always
detected before harm). RPN is S x O x D. Actions are listed with their status, and nothing is
marked done unless it is in the repository.

| # | Element | Failure mode | Effect | Detection / mitigation | S | O | D | RPN | Status |
|---|---|---|---|---|---|---|---|---|---|
| 1 | E-stop NC contact | Welded closed | Channel 1 cannot open B | NO contact still changes; discrepancy > 50 ms latches FAULT | 9 | 2 | 2 | 36 | In design and model checker |
| 2 | E-stop NC loop wire | Broken | Reads as pressed: stop | Fail safe by NC choice | 3 | 3 | 1 | 9 | In design |
| 3 | E-stop NO contact | Fails open, or wire broken | Channel 2 never sees a press | Channel 1 still stops; discrepancy latches FAULT | 9 | 2 | 2 | 36 | In design |
| 4 | E-stop input | Short to 3.3 V | Channel reads constantly healthy or pressed | The other channel disagrees on the next press: FAULT; pre-start e-stop test in the install guide | 9 | 2 | 3 | 54 | Install-guide test to be written |
| 5 | 74LVC1G08 gate | Output stuck high | Channel 1 lost | Weld test before every arm reads VACT with B commanded off | 9 | 1 | 2 | 18 | In design and `weld_detection_series_switches` |
| 6 | BTS7004 A or B | Shorted (welded) | One series switch lost | Weld test (B) and VMID feedback (A) latch FAULT within 30 ms or before arming | 9 | 2 | 2 | 36 | In design and tests |
| 7 | BTS7004 A or B | Open | No motion power | Fail safe; FAULT on feedback mismatch | 3 | 2 | 1 | 6 | In design |
| 8 | STM32 supervisor | Hangs or runs away | Software stops lost | 20 ms independent watchdog resets it (outputs default low with pull-downs); the hardware gate keeps the e-stop working | 9 | 2 | 3 | 54 | In design and firmware |
| 9 | STM32 supervisor | Output pin stuck high | One switch held on | The other switch: B via the gate on an e-stop press; feedback mismatch latches FAULT | 9 | 1 | 3 | 27 | Hardware gate added 2026-12-24 |
| 10 | Safety regulator (3V3_SAFE) | Output collapses | Supervisor and gate unpowered | Switch inputs fall low: both switches open, so it fails safe | 3 | 2 | 1 | 6 | In design |
| 11 | Safety regulator | Overvoltage | Logic damage, unknown state | Buck topology with a 3.6 V max-rated MCU; TVS on the input; bench test planned | 8 | 1 | 5 | 40 | Bench item |
| 12 | Pedal latch coil | Shorted turn, stuck energised | Pedal not released on a stop | Coil is fed from VACT, so VACT off releases it whatever the coil does; mechanical sticking is the residual | 9 | 2 | 4 | 72 | **Action:** latch release-time test in the field protocol |
| 13 | Pedal return spring | Weak or broken | Hydro stays out of neutral | Fault exclusion (OEM part), inspection at service; seat-interlock engine kill as the diverse backup | 10 | 1 | 5 | 50 | **Action:** inspection step in the install guide |
| 14 | Seat-emulation relay | Contacts welded | Engine kill backup lost | Latent: a relay with a mirror contact would detect it | 8 | 2 | 6 | 96 | **Action:** relay with a monitored mirror contact on the next board revision |
| 15 | LoRa link | Interference, range | Remote frames lost | Link-loss stop at 300 ms (S3); fail safe | 4 | 5 | 1 | 20 | In design |
| 16 | Remote battery | Flat | No heartbeat | Link-loss stop; battery percentage sent in every remote frame for the console to show | 3 | 4 | 1 | 12 | In firmware (console display to add) |
| 17 | Remote e-stop button | Broken | Remote stop lost | Machine e-stop and dead-man remain; the pre-start test checks the remote stop | 8 | 2 | 4 | 64 | Install-guide test to be written |
| 18 | Application MCU | Wrong steering or speed command | Erratic path | Heartbeat stops on a hang; the geofence and current limits bound the rest. Not a stop-chain function | 6 | 3 | 4 | 72 | In firmware |
| 19 | Tilt sensor | Silent, or I2C fault | Rollover not detected | No valid reading for 100 ms counts as tilted: stop | 9 | 2 | 1 | 18 | In firmware and tests |
| 20 | Bumper | Switch fails open | Contact not detected | Not diagnosable in operation; pre-start test | 7 | 2 | 6 | 84 | **Action:** two-channel bumper (NC and NO) on the next revision |
| 21 | Pedal actuator on the rocker pedal (D170) | Drives past neutral onto the heel (reverse) side | Machine reverses with no rear sensing | Mechanical neutral stop on the bracket: the actuator's retracted end cannot pass neutral; install check 4.3 | 9 | 1 | 2 | 18 | In design (ADR 0004) |

Highest RPNs after mitigation: 14 (seat relay mirror contact), 20 (bumper single channel), 12 and
18. Items 14 and 20 change hardware, so they belong to the next board revision. Items 4, 12, 13
and 17 are procedures for the installation guide and the field-test protocol.
