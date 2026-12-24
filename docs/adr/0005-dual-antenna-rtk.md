# 0005. Dual-antenna RTK for heading

**Context.** Version 0 used hobby GPS about two metres off and a compass beside the engine. Heading from a magnetometer near a steel frame and engine is unreliable; heading from GNSS velocity is undefined at standstill and during turns on the spot.

**Decision.** A Unicore UM982 with two antennas on a 1 m roof bar gives centimetre position and a direct heading measurement. An error-state EKF fuses it with a BMI088 IMU and rear-wheel tooth counts, so short RTK outages degrade to float rather than stop.

**Consequences.** The receiver is the single most expensive part (see business/unit-economics.md). In simulation, position error is 3.5 cm RMS with a filter NEES of 2.06 against an ideal of 2.

**Status.** Accepted.
