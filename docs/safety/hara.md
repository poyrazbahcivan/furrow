# Hazard analysis and risk assessment

Scope: a Furrow kit fitted to a hydrostatic riding mower (first machine: John Deere D170, 42 in
deck, about 1.5 m/s mowing speed). The operator starts the engine, arms the kit with the remote,
and stays within sight, holding the remote. Starting, refuelling and transport are out of scope.

Method: ISO 12100 hazard identification, then the ISO 13849-1 risk graph (Annex A) for the
required performance level (PLr) of each safety function. The parameters are:

- S1: slight injury (reversible)
- S2: serious injury (irreversible or death)
- F1: seldom exposure, or exposure for short periods
- F2: frequent exposure, or exposure for long periods
- P1: avoidance possible under some conditions
- P2: avoidance scarcely possible

ISO 5395-3 (ride-on mowers) and ISO 18497 (autonomous agricultural machines) were used as
references for hazard lists. This is a design-stage assessment for a source-available project. It is
not a certification.

| ID | Hazard | Situation | S | F | P | PLr | Safety function (requirements) |
|---|---|---|---|---|---|---|---|
| H1 | Machine keeps driving after the operator wants it to stop | Operator presses e-stop or lets go of the remote; v0's pedal stayed pressed on power loss | S2 | F1 | P2 | **d** | Stop on e-stop, remote stop, link loss, app hang (S1, S2, S3, S6, S10) |
| H2 | Run-over or blade contact with a person, child or pet in the path | Someone walks into the lawn while it mows | S2 | F1 | P2 | **d** | E-stop (S1, S2) and bumper (S4), PLr d; radar pause is an additional, non-safety-rated measure |
| H3 | Blades keep turning after a stop | Stop removes drive but not the PTO | S2 | F1 | P2 | **d** | PTO permit cut with drive (S1, S10); the OEM seat interlock kills the engine with the PTO engaged |
| H4 | Rollover on a slope or bank | Lawn edge, ditch, retaining wall | S2 | F1 | P1 | **c** | Tilt stop (S5); geofence keeps a margin from known edges (application, not safety rated) |
| H5 | Machine leaves the intended area | Positioning error, wrong map, radio loss | S2 | F1 | P1 | **c** | Probabilistic geofence pause (application); remote link-loss stop (S3) bounds how far an unsupervised machine can go |
| H6 | Erratic steering or speed from a software fault | Application MCU hangs or computes nonsense | S2 | F1 | P1 | **c** | App heartbeat timeout (S6); actuator current limits; speed bounded by pedal travel limit |
| H7 | Uncontrolled behaviour on a failing battery | Cranking dips, brown-out, loose terminal | S1 | F1 | P1 | **b** | Undervoltage stop (S7); safety domain has its own regulator |
| H8 | Unexpected start-up | Machine moves after a stop is cleared, or on power-up | S2 | F1 | P2 | **d** | Two-step re-arm, rising-edge arm, 2 s start warning with beeper and beacon (S9, S12) |
| H9 | A latent fault defeats the stop chain | Welded switch, broken e-stop wire, MCU stuck | S2 | F1 | P2 | **d** | Weld test before every arm, channel discrepancy and feedback faults latch FAULT (S11, S13), hardware gate on switch B |
| H10 | Attacker arms or drives the machine over the air | Replayed or forged radio frames, rogue Wi-Fi client | S2 | F1 | P2 | **d** | Authenticated remote with replay protection across restarts; the network cannot arm (C1 to C4) |
| H11 | Hot surfaces, fuel, belts | Fitting the kit near the engine and deck | S1 | F1 | P1 | n/a | Installation guide: routing, guards and clearances (not a control function) |

## Notes on the ratings

- F1 throughout reflects supervised use: one operator, in sight, for about 20 minutes a session,
  a few sessions a week. An unsupervised product would move H1, H2 and H8 to F2 and PLr e. That
  is out of scope, and the site says so.
- H2 is the reason obstacle detection exists, but radar and the geofence are not counted as
  safety functions here. The safety argument rests on the operator, the e-stop, the dead-man
  link and the bumper. Radar reduces how often those are needed.
- The final mechanical elements are the pedal latch with the factory return spring (the
  hydrostatic transmission brakes at neutral) and the OEM seat interlock (engine kill). Both drop
  when the actuator rail `VACT` drops, and `VACT` sits behind two series switches. See
  `pl-estimate.md` for how far the electronic estimate covers this.
