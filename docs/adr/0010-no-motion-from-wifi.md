# 0010. Nothing on Wi-Fi can arm the machine

**Context.** The ops console talks to the kit over its Wi-Fi access point. A phone, a laptop or an attacker on that network must never be able to start motion.

**Decision.** Arming needs the physical reset-and-arm button on the remote with the e-stop released. The console can upload missions and request start, pause and abort; the supervisor ignores motion requests unless the remote is armed and the heartbeat is valid. OTA is refused in Auto or with a motion request.

**Consequences.** The console is useful but never sufficient. Threat model T1 to T10 in docs/safety/threat-model.md.

**Status.** Accepted.
