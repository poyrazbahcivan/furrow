# Hardware-in-the-loop bench

`furrow-hil` plays the application processor on the safety supervisor's UART link and checks how
the supervisor reacts. The same test plan runs against the real STM32G071 board or, in CI,
against the same supervisor C code in-process.

```sh
./build/sim/furrow-hil --virtual > results/hil-virtual.json      # CI, every commit
./build/sim/furrow-hil --serial /dev/ttyUSB0 > results/hil-bench.json
```

## Tests

| Test | Pass condition | Virtual result |
|---|---|---|
| Status rate | 45 to 55 Hz | 50 Hz |
| Arm | SAFE to ARMED after reset and arm | 20 ms |
| Motion grant | drive and pedal hold 1.9 to 2.6 s after the request (2 s start warning) | 2000 ms |
| App heartbeat loss | drive off within 150 ms of the last frame | 100 ms |
| Frozen sequence | a resent frame counts as a hang; drive off within 150 ms | 100 ms |
| Corrupted frames | CRC failures never refresh the heartbeat; drive off within 150 ms | 100 ms |
| E-stop | STOPPED with the e-stop cause bit | 20 ms |

Times come from the supervisor's own 50 Hz status frames, so each includes up to 20 ms of
reporting delay. Physical output timing is measured separately (below).

## Wiring (real board)

| Bench | Main board |
|---|---|
| USB-UART TX (3.3 V logic) | LINK_A2S (ESP32 IO21 net, supervisor RX); hold the ESP32 in reset or leave it unpopulated |
| USB-UART RX | LINK_S2A (supervisor TX) |
| GND | GND |
| Bench supply 12.8 V, 3 A limit | J1 power in |
| Logic analyser ch0 | switch A output (mid node) through a 10:1 divider |
| Logic analyser ch1 | switch B output (actuator rail) through a 10:1 divider |
| Logic analyser ch2 | USB-UART TX (marks the last frame sent) |
| Loads | 12 V lamps or a 4 ohm load on each motor output |

With the logic analyser, the physical stop time is the gap from the last frame on ch2 to the
falling edge on ch1. Record it next to the reported time; the gap between them is the output
stage delay. Pair the real remote first (`tools/pair.py`) and keep it in hand: the bench asks
for reset and arm and for the e-stop at the right moments.

## What it does not cover yet

The application firmware itself is not in the loop: the ESP32 does not yet accept simulated
sensors. That is the next bench step, so the full stack can drive the simulated D170.
