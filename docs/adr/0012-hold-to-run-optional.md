# 0012. Hold-to-run is a mode, not the default

**Context.** The remote has a hold-to-run trigger, and the supervisor can require it for any motion (`deadman_required`). Requiring it means the operator does nothing but hold the trigger while the mower works, which removes most of the reason to automate. Without it, the operator's presence rests on the remote's link: the supervisor stops the mower within 300 ms of the last authenticated frame, so switching the remote off, walking out of radio range, a flat battery or a press of its e-stop all stop the machine.

**Decision.** The supervisor ships with hold-to-run off. The link heartbeat, both e-stops, the bumper, tilt and the navigation watchdog stay mandatory. Hold-to-run is a configuration for owners or sites that want it; the model checker covers both configurations (13 requirements, 0 violations in each).

**Consequences.** Operation is attended, not unattended: the operator keeps the remote on and in range. Radio range is longer than line of sight (LoRa reaches far beyond a yard), so "within sight" is an operating rule in the manual, not something the kit enforces. Open item: an optional range limit from the remote's received signal strength. Site and sales copy describe the trigger as optional.

**Status.** Accepted, 2026-12-24.
