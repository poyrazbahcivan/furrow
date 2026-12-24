"""Furrow RTK base station (FBS-1): ESP32-S3-WROOM-1U (external 2.4 GHz antenna for range) and a
connector to a Unicore UM980/UM982 carrier board. USB-C 5 V in powers both; the carrier takes 5 V
directly, the module 3.3 V from an AP2112K. Pin map mirrors firmware/base-esp32s3/src/main.cpp.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from lib import *  # noqa: E402,F403

OUT = Path(__file__).resolve().parent
gnd = Net("GND"); gnd.drive = POWER
vbus, v3 = Net("USB_VBUS"), Net("+3V3")
for n in (vbus, v3):
    n.drive = POWER

# USB-C: power in and native USB console (5.1k CC pull-downs: sink)
j = part("Connector", "USB_C_Receptacle_USB2.0_16P", footprint="Connector_USB:USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal", mpn="GCT USB4105-GF-A")
dp, dm = Net("USB_DP"), Net("USB_DM")
for p in ("A6", "B6"):
    j[p] += dp
for p in ("A7", "B7"):
    j[p] += dm
for p in ("A4", "A9", "B4", "B9"):
    j[p] += vbus
for p in ("A1", "A12", "B1", "B12", "SH"):
    j[p] += gnd
for p in ("A8", "B8"):
    j[p] += NC
for p in ("A5", "B5"):
    r = R("5.1k"); j[p] += r[1]; r[2] += gnd
ul = part("Power_Protection", "USBLC6-2SC6", footprint="Package_TO_SOT_SMD:SOT-23-6", mpn="USBLC6-2SC6")
ul[1] += dp; ul[6] += dp; ul[3] += dm; ul[4] += dm; ul["VBUS"] += vbus; ul["GND"] += gnd
c = C("10uF", C0805); c[1] += vbus; c[2] += gnd

# 3.3 V: AP2112K (600 mA; ESP32-S3 peaks near 350 mA in transmit)
ur = part("Regulator_Linear", "AP2112K-3.3", mpn="AP2112K-3.3TRG1")
ur["VIN"] += vbus; ur["EN"] += vbus; ur["GND"] += gnd; ur["VOUT"] += v3; ur["NC"] += NC
for val, fp in (("1uF", C0603), ("10uF", C0805)):
    c = C(val, fp); c[1] += v3; c[2] += gnd

# ESP32-S3-WROOM-1U: same pinout as the -1 symbol, U.FL antenna footprint
ue = part("RF_Module", "ESP32-S3-WROOM-1", value="ESP32-S3-WROOM-1U-N8", footprint="RF_Module:ESP32-S3-WROOM-1U",
          mpn="ESP32-S3-WROOM-1U-N8", note="U.FL to a 2.4 GHz dipole on the enclosure")
ue["3V3"] += v3
for p in ue.get_pins("GND"):
    p += gnd
for val, fp in (("10uF", C0805), ("100nF", C0603)):
    c = C(val, fp); c[1] += v3; c[2] += gnd
en = Net("ESP_EN"); ue["EN"] += en
r = R("10k"); r[1] += v3; r[2] += en
c = C("1uF", C0603); c[1] += en; c[2] += gnd
boot = Net("ESP_BOOT"); ue["IO0"] += boot
r = R("10k"); r[1] += v3; r[2] += boot
b = part("Switch", "SW_Push", value="BOOT", footprint="Button_Switch_SMD:SW_SPST_TL3342", mpn="TE FSMSM")
b[1] += boot; b[2] += gnd
ue["USB_D+"] += dp; ue["USB_D-"] += dm

gnss_txd, gnss_rxd, pps = Net("GNSS_RXD"), Net("GNSS_TXD"), Net("GNSS_PPS")
ue["IO17"] += gnss_txd    # ESP TX -> receiver RXD
ue["IO18"] += gnss_rxd    # receiver TXD -> ESP RX
ue["IO42"] += pps
led = Net("LED"); ue["IO2"] += led
d = part("Device", "LED", value="green", footprint="LED_SMD:LED_0603_1608Metric", mpn="generic 0603 green")
r = R("1k"); led += r[1]; r[2] += d["A"]; d["K"] += gnd
for p in ue.pins:                 # every other module pin is unused
    if not p.is_connected():
        p += NC

# Receiver carrier (UM980 single antenna, or UM982): 5 V, UART, PPS
jg = conn(6, "GNSS carrier (5V, GND, RXD, TXD, PPS, GND)", "Connector_JST:JST_GH_SM06B-GHS-TB_1x06-1MP_P1.25mm_Horizontal")
for pin, n in zip(range(1, 7), [vbus, gnd, gnss_txd, gnss_rxd, pps, gnd]):
    jg[pin] += n
e = tvs("ESD 5V", "Nexperia PESD5V0S1BL", fp="Diode_SMD:D_SOD-882"); e[1] += vbus; e[2] += gnd

if __name__ == "__main__":
    stable_tags()
    ERC()
    write_netlist(OUT / "furrow_base.net")
    n, lines = bom(OUT / "bom.csv")
    print(f"parts {n}, BOM lines {lines}")
