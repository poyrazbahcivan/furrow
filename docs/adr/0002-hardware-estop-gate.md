# 0002. The e-stop gates switch B in hardware

**Context.** The first two-channel design had both stop channels pass through a microcontroller. The safety review (docs/safety/README.md) found that a single latent fault in the supervisor could defeat both channels: a common cause.

**Decision.** The e-stop's normally closed contact drives one input of a 74LVC1G08 AND gate; the supervisor's DRIVE_B request (STM32 PB9) is the other. The gate output enables switch B. Pressing the e-stop removes switch B's enable with no software involved. The normally open contact goes to the supervisor, which opens switch A.

**Consequences.** One extra part and a pull-down. Channel 1 (NC contact, gate, switch B) and channel 2 (NO contact, STM32, switch A) are now diverse. MTTFd per channel is estimated at 1,597 and 980 years (both capped at 100 for PL purposes).

**Status.** Accepted. In `hardware/main-board/furrow_main.py`, ERC clean.
