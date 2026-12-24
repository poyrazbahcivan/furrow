# Furrow safety case

Furrow moves a 200 kg machine with spinning blades, so the safety argument comes first, and it
is written down where anyone can check it. The status is a design-stage case for a source-available
project, **designed toward ISO 13849-1 category 3, PL d. It is not certified.**

| Document | What it answers |
|---|---|
| [hara.md](hara.md) | What can hurt someone, and how good each safety function must be (PLr) |
| [requirements.md](requirements.md) | The 13 safety and 6 security requirements, each traced to its verification |
| [fmea.md](fmea.md) | How each part of the stop chain fails, and what catches it |
| [fta.md](fta.md) | Every combination of faults that could stop the machine from stopping |
| [pl-estimate.md](pl-estimate.md) | The ISO 13849-1 estimate, plus simulated stop distances |
| [threat-model.md](threat-model.md) | What an attacker with a radio, the Wi-Fi or brief physical access can do |

## The argument in five lines

1. Only an independent safety MCU, on its own supply, can energise the actuators. Nothing on
   Wi-Fi, USB or the application MCU can arm the machine.
2. Stopping takes nothing: power off releases the pedal to its spring and drops the OEM engine
   interlock. Every stop cause removes power through two switches in series.
3. The machine e-stop has two diverse contacts. One channel runs through software and one does
   not, so a hung MCU cannot hold the machine on.
4. Every latent fault in the chain is detected before the next arm (weld test, discrepancy,
   feedback), so two faults would have to occur in one session.
5. The supervisor logic is model-checked over every reachable state (39,134 states, 31 million
   transitions, 0 violations), and every requirement has a test.

## Found and fixed while writing this case (2026-12-24)

- A single MCU fault could hold both drive switches on. Fixed with a hardware gate on switch B.
- Radio frames recorded before a supervisor restart could be replayed. Fixed by persisting the
  remote epoch in flash.
- Every 256th boot, the epoch log erased flash with the watchdog running, which would have reset
  the remote mid-erase and lost its epoch. Fixed by compacting the log at boot, before the
  watchdog starts.
- The simulator skipped the 300 ms radio timeout, so radio-loss stop distances were optimistic.
  Fixed; the corrected figures are in pl-estimate.md.

## Open items before any field test

The priority comes from the FMEA and the PL estimate.

1. Bench: measure the pedal latch release time and the hydrostatic stopping distance on grass and
   on a slope (FMEA 12, 13).
2. Bench: confirm every item marked bench in `hardware/README.md`.
3. Installation guide: a pre-start test of both e-stops and the remote stop (FMEA 4, 17); spring
   inspection (FMEA 13).
4. Next board revision: a seat relay with a monitored mirror contact (FMEA 14) and a two-channel
   bumper (FMEA 20).
5. EMC immunity and environmental tests: these add the 35 common-cause points needed for PL d.
6. Production security checklist in threat-model.md.
