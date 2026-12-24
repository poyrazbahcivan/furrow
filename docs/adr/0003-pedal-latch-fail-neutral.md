# 0003. Pedal actuation through a latch that fails to neutral

**Context.** Version 0's actuator held the pedal down even with power removed, so a power loss could leave the tractor driving. The D170's hydrostatic pedal has a factory return spring to neutral.

**Decision.** The actuator moves the pedal through an electromagnetic latch. The latch is energised only while the supervisor allows motion; on any stop or power loss it releases and the factory spring returns the pedal to neutral, where the hydrostatic transmission brakes the machine.

**Consequences.** Stopping depends on the factory spring, so the install guide adds a spring inspection and a pre-start e-stop test. Simulated latch release time constant is 80 ms; the real value must be measured on the bench.

**Status.** Accepted. Measurement pending.
