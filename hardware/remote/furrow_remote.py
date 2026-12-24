"""Furrow handheld remote (FRM-1): STM32G071 + SX1262 LoRa daughterboard, two-contact e-stop
(NC + NO, the same diverse pair as the machine), dead-man trigger, ARM / PAUSE / RESUME buttons,
vibration motor, 1S LiPo with USB-C charging. Pin map mirrors firmware/remote/src/board.h.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from lib import *  # noqa: E402,F403

OUT = Path(__file__).resolve().parent
gnd = Net("GND"); gnd.drive = POWER
vbus, vbat, v3 = Net("USB_VBUS"), Net("VBAT"), Net("+3V3")
for n in (vbus, vbat, v3):
    n.drive = POWER

# USB-C, charge only (5.1k CC pull-downs advertise a sink)
j = part("Connector", "USB_C_Receptacle_USB2.0_16P", footprint="Connector_USB:USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal", mpn="GCT USB4105-GF-A")
for p in ("A4", "A9", "B4", "B9"):
    j[p] += vbus
for p in ("A1", "A12", "B1", "B12", "SH"):
    j[p] += gnd
for p in ("A6", "B6", "A7", "B7", "A8", "B8"):
    j[p] += NC
for p in ("A5", "B5"):
    r = R("5.1k"); j[p] += r[1]; r[2] += gnd
e = tvs("ESD 5V", "Nexperia PESD5V0S1BL", fp="Diode_SMD:D_SOD-882"); e[1] += vbus; e[2] += gnd

# MCP73831 linear charger, 4.2 V, PROG 2k -> 500 mA (0.5 C for a 1000 mAh cell)
uc = part("Battery_Management", "MCP73831-2-OT", mpn="MCP73831T-2ACI/OT")
uc["V_{DD}"] += vbus; uc["V_{SS}"] += gnd; uc["V_{BAT}"] += vbat
r = R("2k"); uc["PROG"] += r[1]; r[2] += gnd
stat = Net("CHG_STAT")
uc["STAT"] += stat
d = part("Device", "LED", value="amber", footprint="LED_SMD:LED_0603_1608Metric", mpn="generic 0603 amber")
r = R("1k"); r[1] += vbus; r[2] += d["A"]; d["K"] += stat
for n in (vbus, vbat):
    c = C("4.7uF", C0805); c[1] += n; c[2] += gnd
jb = conn(2, "LiPo 1S 1000 mAh with PCM (JST-PH)", "Connector_JST:JST_PH_S2B-PH-K_1x02_P2.00mm_Horizontal")
jb[1] += vbat; jb[2] += gnd

# Power switch would defeat the e-stop heartbeat: the remote is always on and sleeps between frames.
ul = part("Regulator_Linear", "AP2112K-3.3", mpn="AP2112K-3.3TRG1")
ul["VIN"] += vbat; ul["EN"] += vbat; ul["GND"] += gnd; ul["VOUT"] += v3; ul["NC"] += NC
for n, val in ((vbat, "1uF"), (v3, "1uF")):
    c = C(val, C0603); c[1] += n; c[2] += gnd

# MCU
us = part("MCU_ST_STM32G0", "STM32G071KBUxN", mpn="STM32G071KBU6")
us["VDD"] += v3
for p in us.get_pins("VSS"):
    p += gnd
for val, fp in (("100nF", C0603), ("4.7uF", C0805)):
    c = C(val, fp); c[1] += v3; c[2] += gnd
nrst = Net("NRST")
us["PF2"] += nrst
c = C("100nF", C0603); c[1] += nrst; c[2] += gnd


def sig(pin, name):
    n = Net(name); us[pin] += n
    return n


vs = sig("PA0", "VSENSE")       # VBAT / 2 (VSENSE_NUM 2)
r = R("100k"); r[1] += vbat; r[2] += vs
r = R("100k"); r[1] += vs; r[2] += gnd
c = C("100nF", C0603); c[1] += vs; c[2] += gnd
lora = {n: sig(p, n) for p, n in (("PA4", "LORA_NSS"), ("PA5", "LORA_SCK"), ("PA6", "LORA_MISO"), ("PA7", "LORA_MOSI"),
                                   ("PB0", "LORA_BUSY"), ("PB1", "LORA_DIO1"), ("PA8", "LORA_NRST"))}
jl = conn(10, "LoRa daughterboard (2x5 2.54)", "Connector_PinSocket_2.54mm:PinSocket_2x05_P2.54mm_Vertical", rows=2)
for pin, n in zip(range(1, 11), [v3, gnd, lora["LORA_NSS"], lora["LORA_SCK"], lora["LORA_MOSI"], lora["LORA_MISO"],
                                  lora["LORA_NRST"], lora["LORA_BUSY"], lora["LORA_DIO1"], gnd]):
    jl[pin] += n

# Buttons: firmware enables internal pull-ups; contacts pull to GND. 100 nF per input for bounce and ESD energy.
inputs = (("PA1", "ESTOP_NC", "E-stop NC contact (mushroom, 2-pole)"), ("PA2", "ESTOP_NO", "E-stop NO contact"),
          ("PA3", "ARM", "ARM"), ("PA9/PA11", "DEADMAN", "Dead-man trigger"), ("PA10/PA12", "PAUSE", "PAUSE"),
          ("PC6", "RESUME", "RESUME"))
je = conn(4, "E-stop block (NC pair, NO pair)", "Connector_JST:JST_PH_S4B-PH-K_1x04_P2.00mm_Horizontal")
jt = conn(2, "Dead-man trigger microswitch", "Connector_JST:JST_PH_S2B-PH-K_1x02_P2.00mm_Horizontal")
for pin, name, label in inputs:
    n = sig(pin, name)
    c = C("100nF", C0603); c[1] += n; c[2] += gnd
    if name == "ESTOP_NC":
        je[1] += n; je[2] += gnd
    elif name == "ESTOP_NO":
        je[3] += n; je[4] += gnd
    elif name == "DEADMAN":
        jt[1] += n; jt[2] += gnd
    else:
        sw = part("Switch", "SW_Push", value=label, footprint="Button_Switch_SMD:SW_SPST_TL3342", mpn="TE FSMSM (IP67 cap)")
        sw[1] += n; sw[2] += gnd
for p in ("PA9/UCPD1_DBCC1", "PA10/UCPD1_DBCC2", "PB6", "PB7", "PB15", "PC14", "PC15", "PD0", "PD1", "PD2", "PD3"):
    us[p] += NC

led = sig("PB8", "LED")
d = part("Device", "LED", value="green", footprint="LED_SMD:LED_0603_1608Metric", mpn="generic 0603 green")
r = R("330"); led += r[1]; r[2] += d["A"]; d["K"] += gnd
vib = sig("PB9", "VIBRATE")
q = part("Transistor_FET", "AO3400A", footprint="Package_TO_SOT_SMD:SOT-23", mpn="AO3400A")
r = R("100"); vib += r[1]; r[2] += q["G"]
r = R("100k"); r[1] += q["G"]; r[2] += gnd
m = part("Motor", "Motor_DC", value="ERM 10 mm coin", footprint="Connector_JST:JST_SH_SM02B-SRSS-TB_1x02-1MP_P1.00mm_Horizontal", mpn="Vybronics VC1026B (via 2p SH)")
mneg = Net("VIB_N")
m[1] += v3; m[2] += mneg; q["D"] += mneg; q["S"] += gnd
dd = schottky("BAT54", "BAT54"); dd["A"] += mneg; dd["K"] += v3

jswd = conn(6, "SWD / Tag-Connect TC2030 pads", "Connector:Tag-Connect_TC2030-IDC-NL_2x03_P1.27mm_Vertical")
for pin, n in zip(range(1, 7), [v3, sig("PA13", "SWDIO"), nrst, sig("PA14", "SWCLK"), gnd, NC]):
    jswd[pin] += n

if __name__ == "__main__":
    stable_tags()
    ERC()  # results print to stdout; CI fails on any "ERC ERROR" or "ERC WARNING" line
    write_netlist(OUT / "furrow_remote.net")
    n, lines = bom(OUT / "bom.csv")
    print(f"parts {n}, BOM lines {lines}")
