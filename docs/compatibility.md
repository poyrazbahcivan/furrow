# Compatibility

Furrow is built for **hydrostatic riding mowers with foot-pedal speed control and a steering
wheel**. It needs four things from a machine; anything else is a profile (`profiles/`).

| Requirement | Why | How to check |
|---|---|---|
| Hydrostatic drive with a spring-centred pedal (rocker or separate forward pedal) | The kit fails to a stop by releasing the pedal to neutral (ADR 0003) | Press the pedal and let go on a slope: the machine must stop on its own |
| Seat switch wired to the engine kill | The kit opens the seat circuit to stop the engine | Lift off the seat with blades engaged: the engine must stop |
| Electric PTO clutch | Blades are switched by the supervisor | A PTO knob or switch, not a lever |
| Steering column reachable below the wheel | The column motor clamps there | About 80 mm of straight column |

Gear-drive and automatic belt (CVT) machines are out of scope: they do not return to a stop when
the pedal or lever is released. Zero-turn mowers (lap bars) need a different actuator set and are
not supported.

## Status by model

| Model | Transmission | Status | Notes |
|---|---|---|---|
| John Deere D170 (2011-2017) | Tuff Torq K46 hydrostatic, single rocker pedal (toe forward, heel reverse) | Design target, profile written | First machine. The actuator works the toe side only, with a hard stop at neutral (ADR 0004) |
| Other hydrostatic pedal tractors | Varies | Unverified | Need a profile and the four checks above |

"Design target" means the kit is designed and simulated for that machine, not field-tested.
A model moves to "Verified" only after the install checks and a measured stop-distance run are
published in `results/`.

## Adding a model

1. Copy `profiles/john-deere-d170.json` and fill every field with its basis (`spec`, `measured`, `target`).
2. Measure the safety fields: bumper offset, half width, pedal spring return, stop distance.
3. Run the simulator with the profile's geometry and attach the Monte Carlo summary.
4. Open a pull request with photos of each mount.
