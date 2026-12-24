# Landscaper pilot proposal

Status: draft for discovery conversations. No crew has agreed to a pilot.

## The offer

A small crew runs one Furrow-equipped lawn tractor on open turf while the operator trims and
edges nearby, the mower in sight. The remote keeps the operator in control: the mower stops within
300 ms if the remote is off, out of range or its e-stop is pressed. This is attended operation, not
an unattended robot (ADR 0012).

Pilot terms (proposal): 8 weeks, one machine, Furrow installs and supports the kit, the crew
logs every run with the ground station logger (`ground/furrow_logger.py`). At the end, the crew
keeps the kit at a pilot discount or returns it.

## What the crew gets

Labour freed during the cut: the operator works on trimming while the mower does the passes.

## Per-acre pricing sheet

Inputs the crew supplies are marked. Machine time comes from simulation.

| Line | Value | Source |
|---|---|---|
| Machine time per acre | 91.5 min | Simulation: 849 m² in 19.2 min at 1.5 m/s, 42 in deck, scaled to 4,047 m². Real yards with more obstacles take longer |
| Crew wage (loaded) | $20/h | Example input; the crew's own figure goes here |
| Labour freed per acre | $30.51 | 91.5 min at the wage above, if the operator works on other tasks throughout |
| Furrow fee per acre cut | $6.00 | Proposal |
| Net to the crew per acre | $24.51 | Labour freed minus fee |

Pricing options to test in discovery (proposals):

1. **Per acre:** $6 per acre cut, logged by the kit, billed monthly, minimum 40 acres a month.
2. **Lease:** $149 a month per machine, kit, support and updates included.
3. **Buy:** full kit at retail, install included.

The question for discovery is which of these a crew owner would choose and why, not whether $6 is
the right number.

## What the pilot measures

Acres cut per week, machine minutes per acre on real properties, interventions per hour (operator
stops), and anything the crew had to redo. These numbers replace the simulated ones above.
