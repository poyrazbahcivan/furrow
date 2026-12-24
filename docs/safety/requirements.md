# Safety requirements (S1 to S13)

The supervisor code (`core/safety/furrow_safety.c`) runs on the STM32G071. The same C file is built
into the host model checker (`tests/test_safety_model.cpp`), which explores every reachable
supervisor state and checks every transition against these requirements.

Last run: 39,134 states and 30,994,128 transitions, with 0 violations, in both the default and
the dead-man-required configuration. The run is non-vacuous: ARMED, pedal hold, PTO and FAULT
are all reached.

"Outputs" means the five final signals: `drive_a`, `drive_b`, `pedal_hold`, `pto`,
`seat_emulate`. Each one de-energises to safe.

| ID | Requirement | Derived from | Verified by |
|---|---|---|---|
| S1 | A local e-stop press (either channel) removes every output in the same 1 ms cycle | H1, H2, H3 | Model checker, `estop_channels_and_discrepancy`, hardware gate on switch B |
| S2 | A remote e-stop frame removes every output in the same cycle | H1, H2 | Model checker, `remote_estop_and_remote_arm` |
| S3 | No authenticated remote frame for more than 300 ms removes every output | H1, H5 | Model checker, `remote_link_loss_stops_within_timeout`, Monte Carlo radio-loss stop |
| S4 | A bumper contact (5 ms debounce) removes every output | H2 | Model checker, `bumper_debounce_and_tilt_sensor_loss` |
| S5 | Tilt beyond 20 degrees, or no valid tilt reading for 100 ms (treated as tilted), removes every output | H4 | Model checker, `bumper_debounce_and_tilt_sensor_loss`, `tilt_integer_math` |
| S6 | No valid application heartbeat for more than 100 ms, or an application stop request, removes every output | H1, H6 | Model checker, `frozen_app_sender_times_out`, Monte Carlo app-hang stop |
| S7 | Supply below 10.5 V for more than 100 ms removes every output | H7 | Model checker |
| S8 | Outputs are on only in ARMED | all | Model checker |
| S9 | ARMED is entered only from SAFE, on a rising edge of the reset button or an authenticated remote arm, with no stop cause active. STOPPED never goes straight to ARMED (two acknowledgements) | H8 | Model checker, `scenario_estop_then_rearm_needs_two_acks` |
| S10 | Both drive channels are commanded identically. PTO and pedal hold are on only while drive and seat emulation are on | H1, H3 | Model checker |
| S11 | FAULT is absorbing: no output, ever, until power cycle | H9 | Model checker |
| S12 | Pedal hold needs a motion request (and the dead-man when configured) and at least 2 s in ARMED (start warning). PTO needs a blade request and the same 2 s | H8 | Model checker |
| S13 | An e-stop channel discrepancy beyond 50 ms, or drive-switch feedback that disagrees with the command beyond 30 ms (including a failed weld test), latches FAULT | H9 | Model checker, `weld_detection_series_switches` |

## Security requirements (from the threat model)

| ID | Requirement | Verified by |
|---|---|---|
| C1 | Remote frames are authenticated (SipHash-2-4, 64-bit tag, 128-bit key paired at installation) | `siphash_reference_vector`, `remote_authentication` (every single-bit flip and 20,000 random packets rejected) |
| C2 | Remote frames carry a strictly increasing counter, so a replayed frame is rejected | `remote_auth_and_replay`, `remote_authentication` |
| C3 | Replay protection holds across supervisor restarts: only a newer remote epoch is accepted after a restart | `replay_after_supervisor_restart_rejected`, `epoch_not_persisted_while_armed` |
| C4 | Nothing on Wi-Fi or USB can arm the machine. The application MCU can request motion and stops; it cannot arm or override a stop | S9 by construction (arming inputs are the reset button and authenticated remote frames only), model checker |
| C5 | Firmware updates need the bearer token and an ECDSA P-256 signature over the image hash; they are refused while mowing or while motion is requested, and refused outright until a signing key is provisioned | `otaHandler` in `firmware/app-esp32s3/src/net.cpp` (code review). Secure boot and anti-rollback in eFuses are not enabled yet: bench item |
| C6 | Application to supervisor frames are CRC protected and stream-resynchronising | `every_single_bit_flip_detected`, `stream_receiver_resyncs` |
