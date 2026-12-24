# Furrow hardware

Circuits are code. Each board is a Python file (SKiDL) that uses KiCad's official symbol
library, runs electrical rules checks, and writes a KiCad netlist and a BOM. A KiCad PCB layout
starts from that netlist (`Pcbnew > File > Import > Netlist`).

| Board | Source | Output | Parts |
|---|---|---|---|
| FMB-1 main board | `main-board/furrow_main.py` | `furrow_main.net`, `bom.csv` | 193 parts, 71 BOM lines |
| FRM-1 handheld remote | `remote/furrow_remote.py` | `furrow_remote.net`, `bom.csv` | 41 parts, 27 BOM lines |
| FBS-1 RTK base station | `base-station/furrow_base.py` | `furrow_base.net`, `bom.csv` | 19 parts, 14 BOM lines |

```sh
tools/fetch_kicad_libs.sh                         # KiCad 10 symbols at the pinned commit
.venv/bin/python hardware/main-board/furrow_main.py
.venv/bin/python hardware/remote/furrow_remote.py
.venv/bin/python hardware/base-station/furrow_base.py
.venv/bin/python tools/check_pinmap.py           # firmware pin maps vs. netlists: 71 checks
python3 tools/check_footprints.py                # every footprint exists in KiCad's library
```

Three checks gate every change: SKiDL ERC (0 errors, 0 warnings on both boards), the pin map
check (each firmware pin define lands on the net the hardware intends, no two MCU pins share a
signal net, all analog inputs on ADC1), and the footprint check against the official footprint
library file list.

ERC earned its keep on the first run. It caught a silent short: SKiDL matched the LIS3DH's
`SDO` by name against pad 6, whose alternate names include `SDO`, and merged `I2C_SDA` into
`+3V3_SAFE`. Parts with ambiguous alternate pin names are now wired by pad number.

## Architecture

Two independent domains on one board, each with its own regulator.

**Safety domain** (`+3V3_SAFE`): STM32G071 supervisor, LIS3DH tilt sensor, LoRa daughterboard
(SX1262, 868 or 915 MHz variant), e-stop / bumper / reset inputs, both drive-switch controls,
the latch, PTO and seat outputs. Nothing in the application domain can power it down, hold it
in reset, or drive its outputs.

**Application domain** (`+3V3`, `+5V`): ESP32-S3 (navigation, estimation, Wi-Fi), BMI088 IMU,
CAN transceiver, two H-bridges, GNSS and radar connectors.

**Actuator supply**: `VBAT_PROT -> BTS7004 A -> VMID -> BTS7004 B -> VACT`. The H-bridges, the
pedal latch, the PTO relay and the seat-switch relay all run from `VACT`. Opening either switch
removes motion power, the latch drops, and the machine's own seat switch logic stops the
engine. The supervisor reads `VMID` (FB_A) and `VACT` (FB_B) and runs a weld test before every
arm: B held open with A closed must read `VACT` low. A welded switch blocks arming
(`FS_F_RELAY_FB`).

**Hardware path on channel B.** Switch B's input is `DRIVE_B AND ESTOP_A` through a 74LVC1G08 on
the safety rail (`DRIVE_B_GATED`). Pressing the e-stop opens switch B in hardware, within the gate
and BTS7004 turn-off time (microseconds, then tens of microseconds), even if the supervisor has hung
with both outputs stuck high. Without it, one MCU fault could hold both series switches on. A 100k
pull-down keeps the gate input low while the MCU is in reset. With `ESTOP_A` high the gate input
sits at 3.3 V x 10k / 12k = 2.75 V, above the gate's 2.0 V VIH at 3.3 V. The supervisor still
sees both e-stop channels, and its 30 ms feedback window covers the hardware opening B before
firmware does. See docs/safety/pl-estimate.md.

The beacon runs from `VBAT_PROT` on purpose, so the warning light still works while the
machine is disarmed or stopped.

## Design calculations

Values computed from datasheet parameters. Items marked **bench** must be confirmed on the
first built board before any field test.

### Power input

| Item | Choice | Reason |
|---|---|---|
| Fuse | 30 A ATO blade | Above peak actuator load (two bridges at stall, about 25 A), below the harness rating |
| Reverse battery | LM74700-Q1 + 60 V N-FET | At 20 A a Schottky drops 0.45 V and burns 9 W; a 3 mOhm FET burns 1.2 W |
| Load dump | SMCJ26CA, 1500 W | 26 V standoff survives a 24 V jump start; clamps load-dump and inductive spikes near 42 V, inside the 65 V rating of everything on VBAT |
| Bulk | 470 uF 50 V + 2 x 4.7 uF 100 V | Holds the rail through starter-motor dips and absorbs motor regeneration |

### Regulators (LMR36510, 1.0 V reference, 400 kHz)

| Rail | Feedback | Output | Inductor ripple at 12 V / 14.4 V in |
|---|---|---|---|
| +5V | 100k / 24.9k | 5.016 V | 0.33 A / 0.37 A (22 uH) |
| +3V3 | 100k / 43.2k | 3.315 V | 0.27 A / 0.29 A |
| +3V3_SAFE | 100k / 43.2k | 3.315 V | 0.27 A / 0.29 A |

Enable divider 100k / 24.9k: rising UVLO 6.2 V, so regulators stay off during cranking
brown-outs below that instead of half-booting the MCUs. Ripple is 27 to 37 % of 1 A, inside
the 20 to 40 % band TI recommends. **bench**: loop stability and thermal at full load.

### Sensing

| Signal | Network | Range |
|---|---|---|
| VSENSE (battery) | 100k / 10k, x11 | 0 to 36.3 V full scale, matches `VSENSE_NUM 11` |
| FB_A, FB_B (rail feedback) | 47k / 22k, BAT54 clamp to +3V3_SAFE | 10.5 V reads 3.35 V (logic high); 14.4 V clamps at about 3.6 V; clamp current 0.23 mA |
| STEER_IS, PEDAL_IS | R_IS 1k, 1k series, 10 nF | 51 mV/A (kILIS 19.5k typ.), 30 A reads 1.54 V. **bench**: kILIS spread is +-20 %, calibrate per board |
| Safety inputs | 1k source, 1k series, 10k pull-down, 100 nF | 1.6 kHz filter, far faster than the 5 ms firmware debounce and 50 ms channel discrepancy window |

E-stop channel A is a normally-closed loop (closed = high = healthy). Channel B is a normally-open
contact on the same mushroom head (open = low = healthy). A short to ground, a short to the
supply, or a broken wire changes one channel and not the other, which the supervisor flags as
a discrepancy. This is the diverse two-channel pattern used for category 3 stop circuits.

### Power stages

| Part | Conduction loss | Note |
|---|---|---|
| BTN8982TA bridge (one high side + one low side, about 10 mOhm) | 1.0 W at 10 A, 4.0 W at 20 A | Steering at 5 A continuous is 0.25 W. Firmware trips at the measured limit for 200 ms |
| BTS7004-1EPP (about 4 mOhm) | 0.4 W at 10 A, 1.6 W at 20 A | Exposed pad to a copper pour with vias. **bench**: case temperature at 15 A |
| Low-side outputs (BUK9Y30-75B class, LFPAK56) | under 50 mW at 2 A | TVS clamp (SMBJ33A) instead of a freewheel diode: coil current decays in microseconds, so the latch releases fast |

### Remote battery life

SF7, 500 kHz, 28-byte frame: 16.7 ms time on air. At 10 frames per second with the SX1262 at
+22 dBm (118 mA in transmit), plus MCU and regulator quiescent current, the average is about
21 mA: roughly 47 hours on a 1000 mAh cell, several full mowing days per charge.

## Parts without an official KiCad symbol

* **SX1262 radio**: a 2x5 daughterboard socket (power, SPI, BUSY, DIO1, NRST). The radio sits
  on a small certified module carrier, which keeps the main board out of intentional-radiator
  certification and lets one board ship in 868 MHz and 915 MHz regions.
* **GNSS (UM982) and radar (IWR6843AOP)**: off-board modules on locking JST-GH connectors,
  mounted where their antennas need to be (rear mast, front bumper).
* **IMU**: the BMI088 has an official symbol and footprint, was built for drones and other
  high-vibration robots, and has separate gyro and accelerometer dies. The firmware driver
  (`firmware/app-esp32s3/src/drivers.cpp`) targets it directly.
* **N-MOSFETs in LFPAK56**: a small custom symbol whose pads follow KiCad's
  `Package_TO_SOT_SMD:LFPAK56` footprint (1 to 3 source, 4 gate, 5 drain). **bench**: confirm
  the chosen part's pinout against that footprint before ordering.

## Before the first board order

1. Import both netlists into KiCad 10 and run KiCad's own ERC and the footprint assignment
   check.
2. Layout rules: separate ground pours for power stages and logic, joined at the input
   connector; the BTS7004 and BTN8982 exposed pads on 2 oz copper with thermal vias; the
   LMR36510 hot loop (input capacitors, VIN, PGND) as tight as the datasheet layout.
3. Confirm the items marked **bench** above on the first assembled board.
