# 0011. RTK corrections over signed ESP-NOW

**Context.** RTK needs a stream of corrections (RTCM 3, about 1 to 2 kB/s) from a base station.
The kit's only LoRa radio belongs to the safety domain and carries the remote heartbeat; mixing
correction traffic onto it would couple navigation load to the stop chain. NTRIP needs internet,
which a back yard often lacks.

**Decision.** The base station (ESP32-S3 and a UM980/UM982) broadcasts each RTCM frame over
ESP-NOW on the kit's Wi-Fi channel. Frames are split into 250-byte packets with a session, a
counter and a SipHash-2-4 tag under a key paired with `tools/pair.py --base`. The kit's
application processor reassembles them, checks CRC-24Q and writes them into the UM982's port.

**Consequences.** No extra radio on the kit. Lost corrections degrade the fix to float, which the
autopilot already handles by pausing; they cannot affect a stop. The code is shared core
(`core/src/rtcm.cpp`) with 47 host-test checks, including a published RTCM 1005 CRC vector.
Range must be checked in the field; 802.11b with an external antenna on the base is expected to
cover a residential lot.

**Status.** Accepted. Both firmwares build; not yet tested on hardware.
