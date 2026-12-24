# 0001. A separate safety microcontroller owns every motion output

**Context.** Version 0 ran safety logic on the same Wi-Fi chip as navigation. A crash, a stack overflow or a bad OTA image could leave the drive engaged. ISO 13849 category 3 needs a single fault to never cause loss of the safety function.

**Decision.** An STM32G071 on its own 3.3 V regulator runs a bare-metal 1 kHz loop that owns switch A, the pedal latch, PTO and seat outputs, and supervises the ESP32-S3 through an authenticated heartbeat. The application processor can request motion; it cannot hold, power down or reset the supervisor.

**Consequences.** Two firmware images and a UART protocol to maintain. The supervisor's logic is small enough to model-check exhaustively (39,134 states). Common-cause faults between the two processors (shared 12 V input, board, temperature) are handled in the CCF score, currently 55 of 65.

**Status.** Accepted. Verified by `tests/test_safety_model.cpp` and `tests/test_safety_app.cpp`.
