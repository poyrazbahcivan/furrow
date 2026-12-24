# 0004. Forward-only operation

**Context.** The D170 (Tuff Torq K46 hydrostatic) has one rocker pedal: toe down drives forward, heel down drives in reverse, and a spring centres it in neutral. Reversing needs rear sensing the kit does not have, and backing over someone is the ride-on hazard to design out first.

**Decision.** The kit only ever presses the toe (forward) side. The actuator's retracted end sits against a mechanical stop at the pedal's neutral position, so no software fault, stuck actuator or wiring fault can push the heel side. The planner joins passes with forward Dubins curves at a 1.2 m turning radius, so no manoeuvre needs reverse. Reverse stays under the operator's foot only.

**Consequences.** The pedal bracket carries the neutral stop; the install guide checks that the actuator cannot move the pedal past neutral. Some corners take a wider loop (one source of the 37.5% double-cut fraction). No rear radar is needed. Tight spaces are left for manual mowing and marked as no-go areas.

**Status.** Accepted.
