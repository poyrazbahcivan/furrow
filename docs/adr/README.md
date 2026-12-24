# Architecture decision records

One file per decision that would be expensive to reverse. Format: context, decision, consequences, status.

| # | Decision | Status |
|---|---|---|
| [0001](0001-independent-safety-mcu.md) | A separate safety microcontroller owns every motion output | Accepted |
| [0002](0002-hardware-estop-gate.md) | The e-stop gates switch B in hardware, with no software in the path | Accepted |
| [0003](0003-pedal-latch-fail-neutral.md) | Pedal actuation through a latch that releases on power loss | Accepted |
| [0004](0004-forward-only.md) | Forward-only operation; the reverse pedal is never actuated | Accepted |
| [0005](0005-dual-antenna-rtk.md) | Dual-antenna RTK for heading, fused with IMU and wheel ticks | Accepted |
| [0006](0006-pure-pursuit.md) | Pure pursuit over Stanley as the shipped path tracker | Accepted |
| [0007](0007-one-core-three-targets.md) | One C++17 core for firmware, simulator and browser | Accepted |
| [0008](0008-lora-siphash-heartbeat.md) | LoRa heartbeat authenticated with SipHash-2-4 and persisted epochs | Accepted |
| [0009](0009-circuits-as-code.md) | Circuits written as code (SKiDL) on KiCad's official libraries | Accepted |
| [0010](0010-no-motion-from-wifi.md) | Nothing on Wi-Fi can arm the machine | Accepted |
| [0011](0011-signed-espnow-corrections.md) | RTK corrections over signed ESP-NOW from the base station | Accepted |
| [0012](0012-hold-to-run-optional.md) | Hold-to-run is a mode, not the default | Accepted |
