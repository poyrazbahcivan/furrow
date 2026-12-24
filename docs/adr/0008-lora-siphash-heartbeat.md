# 0008. LoRa heartbeat with SipHash-2-4 and persisted epochs

**Context.** The remote is a dead-man device: the machine may only move while it hears the operator. A plain radio link can be spoofed or replayed.

**Decision.** The remote sends a frame ten times a second over SX1262 LoRa, tagged with SipHash-2-4 under a per-pair key, carrying a counter and an epoch. The supervisor rejects old counters, persists the epoch in flash (never while armed, never erasing at runtime), and stops the machine after 300 ms without a valid frame.

**Consequences.** The review found replay after a supervisor restart and a flash erase that could outlast the 20 ms watchdog; both are fixed with tests (`replay_after_supervisor_restart_rejected`). SipHash gives authenticity, not secrecy, which is enough for a heartbeat.

**Status.** Accepted.
