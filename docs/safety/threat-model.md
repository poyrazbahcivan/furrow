# Threat model

Assets: control of a 200 kg machine with spinning blades; the owner's yard map; the firmware.
Adversaries: a curious neighbour with a software-defined radio, a person on the mower's Wi-Fi,
or someone with brief physical access. Nation-state attackers are out of scope.

Trust boundaries:

```
 [remote] --LoRa, authenticated--> [safety MCU] <--UART, CRC--> [application MCU] <--Wi-Fi, token-- [ops console]
                                        |                                                     \
                                 owns every actuator                                          USB console
```

The rule that shapes everything: **only the safety MCU energises actuators, and only the
physical reset button or an authenticated remote frame can arm it.** A fully compromised
application MCU can request motion and stop the machine. It cannot arm the machine or
override a stop.

| # | Threat (STRIDE) | Attack | Mitigation | Residual risk |
|---|---|---|---|---|
| T1 | Spoofing | Forge remote frames to arm or drive | SipHash-2-4 tag (64 bit) under a 128-bit key paired at installation; every bit flip and 20,000 random packets rejected in tests | Key extraction needs physical access to the remote or main board with SWD unlocked: set flash readout protection (RDP level 1) at production |
| T2 | Spoofing (replay) | Record a real arm frame and replay it later | Strictly increasing counter per frame | See T3 |
| T3 | Spoofing (replay after restart) | Wait for or force a supervisor restart (supply glitch), then replay a frame recorded before it | **Fixed 2026-12-24.** The supervisor persists the highest accepted remote epoch in flash. After a restart it accepts only a newer epoch, which the remote starts at every power-up | A frame from a new epoch, accepted while ARMED, is persisted only after the machine disarms. If the supervisor restarts in that window, frames from that one epoch could be replayed. Arming still needs the 2 s start warning and an application motion request |
| T4 | Denial of service | Jam 915 MHz | Link loss stops the machine within 300 ms | Availability only: a jammer can stop mowing, never start it |
| T5 | Tampering | Rogue client on the mower's Wi-Fi sends missions or commands | WPA2 access point; per-machine bearer token (32 characters, generated on first boot, shown once on USB) on every request | A stolen token can upload a mission or start a mission on an already-armed machine, inside the geofence. Arming stays physical |
| T6 | Tampering | Malicious firmware over the air | ECDSA P-256 signature over the image hash; refused while mowing; refused until a key is provisioned | Secure boot and eFuse anti-rollback are not enabled yet (an older signed image can be reinstalled): enable at production |
| T7 | Tampering | Physical: bridge the e-stop loop, or cut the bumper | Two diverse e-stop channels (a bridged NC loop shows as a discrepancy on the next press) | An owner deliberately defeating safety is out of scope, as with any machine |
| T8 | Information disclosure | Read the yard map or telemetry from Wi-Fi | Token required for all API routes, including the telemetry subscription; WPA2 with a per-kit passphrase generated on first boot; at most 2 stations | The telemetry WebSocket is unencrypted inside WPA2; acceptable for yard data |
| T9 | Elevation | Compromise the application MCU through the HTTP parser | Fixed-size buffers, bounds-checked mission decoder (fuzzed by `test_mission`: 3,649 checks, including truncated and corrupted files) | Worst case equals a malicious application: it can request motion and stop the machine. It cannot arm (C4) |
| T10 | Repudiation | "The machine started by itself" | Event log with stop causes in the console; the supervisor status carries the cause bits | Logs live on the ESP32 and the console, so they are not tamper-evident |
| T11 | Spoofing, tampering | Broadcast false RTK corrections so the kit believes it is somewhere else and drives past the fence | Corrections are signed with SipHash-2-4 under a separate base-station key (`furrow::rtcm`), counters reject replays within a session, the reassembled frame must pass CRC-24Q, and an unpaired kit ignores corrections entirely. The geofence still uses the filter's uncertainty, and the bumper and radar do not depend on GNSS | A replay of an old session after a base reboot is accepted by the link and must be rejected by the receiver's correction-age limit; GNSS signal spoofing (fake satellites) is out of scope for the link and needs receiver-level detection |

## Production checklist (security)

1. RDP level 1 on both STM32s (blocks SWD readout of the pairing key).
2. A unique pairing key per kit, generated at the factory and never reused.
3. ESP-IDF secure boot v2 and flash encryption, plus anti-rollback in eFuse.
4. Provision the OTA signing key, and keep the private key offline.
5. Print the per-kit Wi-Fi passphrase (already generated on first boot) on the kit label, and add an option to turn the access point off while parked.
