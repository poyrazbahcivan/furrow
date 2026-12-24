# Vehicle profiles

A profile describes one tractor model to the kit: geometry for the planner and controller,
drive and steering limits, and where the kit mounts. One JSON file per model.

Every numeric field is an object with a `value` and a `basis`:
- `spec`: from the manufacturer's published specification (cite it in `source`),
- `measured`: measured on a real machine (give the method in `source`),
- `target`: a design target not yet measured. Planned rule (not yet implemented in firmware):
  Auto is refused while any safety field (marked `safety: true`) is still a `target`.

| Field | Unit | Safety | Meaning |
|---|---|---|---|
| `wheelbase` | m | | rear axle to front axle |
| `maxSteer` | rad | | road-wheel angle at full lock |
| `minTurnRadius` | m | | planner radius at the rear axle, with margin |
| `deckWidth` | m | | cutting width |
| `deckOffset` | m | | deck centre ahead of the rear axle |
| `bumperOffset` | m | yes | front bumper ahead of the rear axle |
| `halfWidth` | m | yes | half the widest point, deck included |
| `vMaxFwd` | m/s | yes | top forward speed |
| `autoSpeedMax` | m/s | yes | the kit's speed cap in Auto |
| `stopDistance95` | m | yes | measured stop distance from `autoSpeedMax`, 95th percentile |
| `pedalSpringReturn` | s | yes | pedal release to neutral |
| `steerTorquePeak` | N m | | peak torque at the steering wheel, standstill on grass |
| `lockToLockTurns` | turns | | steering wheel turns, lock to lock |
