# Crowd Supply campaign draft

Status: draft. Crowd Supply reviews projects before launch; this is the material for that
application, not a live page. Check their current fee and fulfilment terms before setting prices
(the margin model assumes 15% platform fee and 8% fulfilment).

## Page copy

**Furrow: make the riding mower you own mow by itself.**

Furrow is a retrofit kit for lawn tractors. It turns the steering column with a motor, works the
drive pedal with an actuator, and follows a mowing plan with centimetre RTK GNSS. A separate safety
processor holds the e-stop, the bumper and a dead-man remote, and cuts drive power in hardware if
anything goes quiet.

You stay in charge: the mower stops within 300 ms if the remote is switched off, leaves radio range
or has its e-stop pressed. Operation is attended: keep the remote with you and the mower in sight.
A hold-to-run mode is there for anyone who wants motion only while a trigger is held.

What is proven so far, all in simulation and stated as such:

- 200 seeded Monte Carlo runs on an 849 m² yard: 97.46% of the lawn cut, 6.6 cm RMS path
  tracking, 0 collisions.
- Stops from 1.5 m/s: e-stop 0.56 m mean, link loss 0.85 m mean, processor hang 0.67 m mean.
- Safety supervisor C code model-checked: 39,134 states, 13 requirements, 0 violations.

Field testing on the first machine (a John Deere D170) comes before the campaign launches; the
campaign page will show that footage and its numbers, not simulator renders presented as real.

Everything is open: firmware, the C++ planning and estimation core, schematics, CAD.

## Tiers (proposals)

| Tier | Contents | Price |
|---|---|---|
| Base station | FBS-1 board, GNSS module, antenna, enclosure | $449 |
| Electronics kit | Main board, safety supervisor, remote, IMU, radar, RTK module and antennas; bring your own motor and actuator | $899 |
| Full kit | Electronics kit plus steering motor, gear set, pedal actuator, brackets, harness | $1,999 |
| Full kit + base station | Both | $2,399 |

The bundle saves $49 against buying both. Supported at launch: John Deere D170 (42 in deck).
Other models need a vehicle profile and a bracket check; see `docs/compatibility.md`.

## Timeline (from campaign close)

| Weeks | Step |
|---|---|
| 0 to 4 | Order long-lead parts (RTK modules, radar, actuators) against confirmed pledges |
| 4 to 8 | Board build (contract assembler), first-article inspection |
| 8 to 12 | Bench test every board on the HIL bench (`furrow-hil --serial`), pack |
| 12 to 14 | Ship to Crowd Supply for fulfilment |

## Risks, stated plainly

- **Field validation.** Results to date are simulation. If field tests show the hydrostatic drive
  or column torque differ from the targets, parts change before shipping.
- **Safety certification.** The supervisor is designed toward ISO 13849 category 3, PL d, but is
  not certified. The kit is sold for attended use with the remote (ADR 0012).
- **Parts.** The RTK module and radar are single-source. Prices in the margin model are distributor
  listings from 2026-12-24.
- **Fit.** Only the D170 is supported at launch.
