"""Furrow main board (FMB-1): 12 V automotive supply, independent safety domain (STM32G071 + LoRa
daughterboard + LIS3DH), dual-channel actuator supply switching with weld sensing, two H-bridges,
application domain (ESP32-S3 + BMI088 + CAN), and harness connectors.

Run: .venv/bin/python hardware/main-board/furrow_main.py  ->  furrow_main.net, bom.csv, erc.log
Pin assignments mirror firmware/safety-stm32g0/src/board.h and firmware/app-esp32s3/src/board.hpp;
tools/check_pinmap.py cross-checks them against this netlist.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from lib import *  # noqa: E402,F403

OUT = Path(__file__).resolve().parent

# ------------------------------------------------------------------ nets
gnd = Net("GND"); gnd.drive = POWER
vbat_in, vbat_f, vbat = Net("VBAT_IN"), Net("VBAT_F"), Net("VBAT_PROT")
vbat_in.drive = POWER
v5, v3, v3s = Net("+5V"), Net("+3V3"), Net("+3V3_SAFE")
vmid, vact = Net("VMID"), Net("VACT")
for _n in (vbat_f, vbat, vmid, vact):
    _n.drive = POWER


# ------------------------------------------------------------------ power input and protection
j1 = conn(2, "Power in 12 V (Molex Mega-Fit 2p)", "Connector_Molex:Molex_Mega-Fit_76825-0002_2x01_P5.70mm_Horizontal")
j1[1] += vbat_in; j1[2] += gnd
f1 = part("Device", "Fuse", value="30A ATO", footprint="Fuse:Fuseholder_Blade_ATO_Littelfuse_Pudenz_2_Pin", mpn="Littelfuse 0287030.PXCN + holder", note="blade fuse, harness-replaceable")
f1[1] += vbat_in; f1[2] += vbat_f
# Ideal-diode reverse-battery protection: LM74700-Q1 drives an N-MOSFET (drop ~ I x Rds instead of a diode's 0.4 V at 25 A).
u1 = part("Power_Management", "LM74700", value="LM74700-Q1", mpn="LM74700QDBVRQ1")
q1 = nmos_lfpak56("NMOS 60V <=3mOhm", "TBD: 60 V, <= 3 mOhm, LFPAK56, AEC-Q101", note="ideal-diode pass FET; source = battery side")
q1["S"] += vbat_f; q1["D"] += vbat
u1["ANODE"] += vbat_f; u1["CATHODE"] += vbat; u1["GATE"] += q1["G"]; u1["GND"] += gnd; u1["EN"] += vbat_f
c = C("100nF", C0603); u1["VCAP"] += c[1]; c[2] += vbat_f
# Load dump / jump start: bidirectional 1500 W TVS, 26 V standoff (survives 24 V jump start), ~42 V clamp.
d1 = tvs("SMCJ26CA", "Littelfuse SMCJ26CA"); d1[1] += vbat; d1[2] += gnd
cb = part("Device", "C_Polarized", value="470uF 50V", footprint="Capacitor_THT:CP_Radial_D12.5mm_P5.00mm", mpn="Panasonic EEU-FR1H471")
cb[1] += vbat; cb[2] += gnd
for _ in range(2):
    c = C("4.7uF 100V", "Capacitor_SMD:C_1210_3225Metric"); c[1] += vbat; c[2] += gnd


def buck(vout_net, rbot, label):
    """LMR36510 (4.2-65 V in, 1 A) buck. Vout = 1.0 V x (1 + 100k / Rbot). UVLO ~6 V via EN divider."""
    u = part("Regulator_Switching", "LMR36510ADDA", value=f"LMR36510 {label}", mpn="LMR36510ADDAR")
    u["VIN"] += vbat; u["PGND"] += gnd; u["PAD"] += gnd
    for _ in range(2):
        c = C("4.7uF 100V", "Capacitor_SMD:C_1210_3225Metric"); c[1] += vbat; c[2] += gnd
    c = C("100nF 100V", C0603); c[1] += vbat; c[2] += gnd
    en = Net(f"EN_{label}")
    r = R("100k"); r[1] += vbat; r[2] += en
    r = R("24.9k"); r[1] += en; r[2] += gnd
    u["EN"] += en
    c = C("1uF", C0603); u["VCC"] += c[1]; c[2] += gnd
    sw = Net(f"SW_{label}")
    u["SW"] += sw
    c = C("100nF", C0603); u["BOOT"] += c[1]; c[2] += sw
    l = part("Device", "L", value="22uH", footprint="Inductor_SMD:L_Bourns_SRR1260", mpn="Bourns SRR1260-220M")
    l[1] += sw; l[2] += vout_net
    for _ in range(2):
        c = C("22uF 16V", C1206); c[1] += vout_net; c[2] += gnd
    fb = Net(f"FB_{label}")
    r = R("100k"); r[1] += vout_net; r[2] += fb
    r = R(rbot); r[1] += fb; r[2] += gnd
    u["FB"] += fb
    u["PG"] += NC
    vout_net.drive = POWER
    return u


buck(v5, "24.9k", "5V")         # radar, GNSS carrier, wheel sensors
buck(v3, "43.2k", "3V3")        # ESP32-S3, BMI088, CAN transceiver
buck(v3s, "43.2k", "3V3_SAFE")  # safety domain: its own regulator, so an app-domain fault cannot take it down

# ------------------------------------------------------------------ safety MCU
us = part("MCU_ST_STM32G071", "STM32G071KBUxN", mpn="STM32G071KBU6") if False else \
     part("MCU_ST_STM32G0", "STM32G071KBUxN", mpn="STM32G071KBU6")
us["VDD"] += v3s
for p in us.get_pins("VSS"):
    p += gnd
for val, fp in (("100nF", C0603), ("4.7uF", C0805)):
    c = C(val, fp); c[1] += v3s; c[2] += gnd
nrst = Net("NRST_S")
us["PF2"] += nrst
c = C("100nF", C0603); c[1] += nrst; c[2] += gnd


def sig(pin_name, net_name):
    n = Net(net_name)
    us[pin_name] += n
    return n


# Supply sense: VBAT -> 100k / 10k -> PA0 (VSENSE_NUM 11)
vs = sig("PA0", "VSENSE")
r = R("100k"); r[1] += vbat; r[2] += vs
r = R("10k"); r[1] += vs; r[2] += gnd
c = C("100nF", C0603); c[1] += vs; c[2] += gnd

link_s2a, link_a2s = sig("PA2", "LINK_S2A"), sig("PA3", "LINK_A2S")
lora = {n: sig(p, n) for p, n in (("PA4", "LORA_NSS"), ("PA5", "LORA_SCK"), ("PA6", "LORA_MISO"),
                                   ("PA7", "LORA_MOSI"), ("PB0", "LORA_BUSY"), ("PB1", "LORA_DIO1"), ("PA8", "LORA_NRST"))}
scl, sda = sig("PB6", "I2C_SCL"), sig("PB7", "I2C_SDA")
for n in (scl, sda):
    r = R("4.7k"); r[1] += v3s; r[2] += n
drive_a, drive_b = sig("PB8", "DRIVE_A"), sig("PB9", "DRIVE_B")
pedal_hold, pto = sig("PD2", "PEDAL_HOLD"), sig("PD3", "PTO"),
seat, beeper = sig("PC14", "SEAT_EMU"), sig("PC15", "BEEPER")
fb_a, fb_b = sig("PD0", "FB_A"), sig("PD1", "FB_B")
led_s = sig("PB15", "LED_S")
d = part("Device", "LED", value="green", footprint="LED_SMD:LED_0603_1608Metric", mpn="generic 0603 green")
r = R("1k"); led_s += r[1]; r[2] += d["A"]; d["K"] += gnd
swdio, swclk = sig("PA13", "SWDIO"), sig("PA14", "SWCLK")
estop_a, estop_b = sig("PA1", "ESTOP_A"), Net("ESTOP_B")
bumper, reset_btn = Net("BUMPER"), sig("PC6", "RESET_BTN")
us["PA9/PA11"] += estop_b   # pad 22: PA11 (native function)
us["PA10/PA12"] += bumper   # pad 23: PA12 (native function)
for p in ("PA9/UCPD1_DBCC1", "PA10/UCPD1_DBCC2"):
    us[p] += NC

# LIS3DH tilt sensor (I2C, address 0x19)
ua = part("Sensor_Motion", "LIS3DH", mpn="LIS3DHTR")
ua["VDD"] += v3s; ua["VDD_IO"] += v3s
for p in ua.get_pins("GND"):
    p += gnd
# Pads by number: pad 6 carries the alternate names SDA/SDI/SDO, so name lookups are ambiguous.
ua[4] += scl; ua[6] += sda; ua[7] += v3s; ua[8] += v3s   # SPC, SDA, SDO/SA0 high (0x19), CS high (I2C)
for p in ("INT1", "INT2", "ADC1", "ADC2", "ADC3"):
    ua[p] += NC
for p in ua.get_pins("NC"):
    p += NC
for val, fp in (("100nF", C0603), ("10uF", C0805)):
    c = C(val, fp); c[1] += v3s; c[2] += gnd

# LoRa daughterboard (SX1262 module, 868/915 MHz variants) and SWD
jl = conn(10, "LoRa daughterboard (2x5 2.54)", "Connector_PinSocket_2.54mm:PinSocket_2x05_P2.54mm_Vertical", rows=2)
for pin, n in zip(range(1, 11), [v3s, gnd, lora["LORA_NSS"], lora["LORA_SCK"], lora["LORA_MOSI"], lora["LORA_MISO"],
                                  lora["LORA_NRST"], lora["LORA_BUSY"], lora["LORA_DIO1"], gnd]):
    jl[pin] += n
jswd = conn(10, "SWD (Cortex debug 2x5 1.27)", "Connector_PinHeader_1.27mm:PinHeader_2x05_P1.27mm_Vertical_SMD", rows=2)
for pin, n in zip(range(1, 11), [v3s, swdio, gnd, swclk, gnd, NC, NC, NC, gnd, nrst]):
    jswd[pin] += n


def safety_input(loop_src_pin, in_pin, mcu_net, label):
    """Dry-contact input: 3V3_SAFE -> 1k -> connector -> contact -> connector -> 1k -> MCU, 10k pull-down,
    100 nF filter (1.6 kHz with the 1k: well under the 50 ms discrepancy window), ESD diode at the pin."""
    src, ext = Net(f"{label}_SRC"), Net(f"{label}_EXT")
    r = R("1k"); r[1] += v3s; r[2] += src
    j9[loop_src_pin] += src; j9[in_pin] += ext
    r = R("1k"); r[1] += ext; r[2] += mcu_net
    r = R("10k"); r[1] += mcu_net; r[2] += gnd
    c = C("100nF", C0603); c[1] += mcu_net; c[2] += gnd
    e = tvs("ESD 5V", "Nexperia PESD5V0S1BL", fp="Diode_SMD:D_SOD-882"); e[1] += ext; e[2] += gnd


j9 = conn(8, "Safety I/O (e-stop A/B, bumper, reset)", "Connector_Molex:Molex_Micro-Fit_3.0_43045-0800_2x04_P3.00mm_Horizontal")
safety_input(1, 2, estop_a, "ESTOPA")   # NC loop: closed = high = healthy
safety_input(3, 4, estop_b, "ESTOPB")   # NO contact: open = low = healthy (diverse channel)
safety_input(5, 6, bumper, "BUMPER")
safety_input(7, 8, reset_btn, "RESET")
sw = part("Switch", "SW_Push", value="RESET/ARM", footprint="Button_Switch_SMD:SW_SPST_TL3342", mpn="TE FSMSM")
sw[1] += Net.get("RESET_SRC"); sw[2] += Net.get("RESET_EXT")

# ------------------------------------------------------------------ actuator supply: two high-side switches in series
def profet(vin, vout, ctrl, label):
    u = part("Power_Management", "BTS7004-1EPP", value=f"BTS7004-1EPP {label}", mpn="BTS70041EPPXUMA1")
    u["VS"] += vin
    for p in u.get_pins("OUT"):
        p += vout
    for p in u.get_pins("NC"):
        p += NC
    u["GND"] += gnd
    r = R("4.7k"); r[1] += ctrl; r[2] += u["IN"]
    r = R("4.7k"); r[1] += u["DEN"]; r[2] += gnd    # diagnosis disabled
    r = R("1.2k"); r[1] += u["IS"]; r[2] += gnd     # sense output load
    return u


# Hardware gate on channel B: switch B can only turn on while the MCU asks for it AND the e-stop NC
# loop is closed. Pressing the e-stop opens B through this gate even if the supervisor has hung with
# its outputs stuck high, so the stop no longer depends on one MCU (category 3 for the e-stop function).
drive_b_gated = Net("DRIVE_B_GATED")
ug = part("74xGxx", "74LVC1G08", value="74LVC1G08", footprint="Package_TO_SOT_SMD:SOT-23-5", mpn="SN74LVC1G08DBVR")
ug[1] += drive_b; ug[2] += estop_a; ug[3] += gnd; ug[4] += drive_b_gated; ug[5] += v3s
c = C("100nF", C0603); c[1] += v3s; c[2] += gnd
r = R("100k"); r[1] += drive_b; r[2] += gnd   # gate input defined low while the MCU is in reset

profet(vbat, vmid, drive_a, "A")
profet(vmid, vact, drive_b_gated, "B")


def rail_sense(rail, mcu_net):
    """Rail -> 47k / 22k -> MCU (10.5 V -> 3.35 V, clamped to 3V3_SAFE by a Schottky)."""
    r = R("47k"); r[1] += rail; r[2] += mcu_net
    r = R("22k"); r[1] += mcu_net; r[2] += gnd
    d = schottky(); d["A"] += mcu_net; d["K"] += v3s
    c = C("10nF", C0603); c[1] += mcu_net; c[2] += gnd


rail_sense(vmid, fb_a)
rail_sense(vact, fb_b)
for _ in range(2):
    cb = part("Device", "C_Polarized", value="470uF 35V", footprint="Capacitor_THT:CP_Radial_D10.0mm_P5.00mm", mpn="Panasonic EEU-FR1V471")
    cb[1] += vact; cb[2] += gnd
for _ in range(2):
    c = C("4.7uF 50V", "Capacitor_SMD:C_1210_3225Metric"); c[1] += vact; c[2] += gnd

# ------------------------------------------------------------------ application MCU
ue = part("RF_Module", "ESP32-S3-WROOM-1", value="ESP32-S3-WROOM-1-N16R8", mpn="ESP32-S3-WROOM-1-N16R8")
ue["3V3"] += v3
for p in ue.get_pins("GND"):
    p += gnd
for val, fp in (("10uF", C0805), ("100nF", C0603), ("100nF", C0603)):
    c = C(val, fp); c[1] += v3; c[2] += gnd
en = Net("ESP_EN")
ue["EN"] += en
r = R("10k"); r[1] += v3; r[2] += en
c = C("1uF", C0603); c[1] += en; c[2] += gnd
boot = Net("ESP_BOOT")
ue["IO0"] += boot
r = R("10k"); r[1] += v3; r[2] += boot
b = part("Switch", "SW_Push", value="BOOT", footprint="Button_Switch_SMD:SW_SPST_TL3342", mpn="TE FSMSM")
b[1] += boot; b[2] += gnd


def esp(pin, name):
    n = Net.get(name) or Net(name)
    ue[pin] += n
    return n


esp("IO21", "LINK_A2S"); esp("IO47", "LINK_S2A")
# 33 ohm series resistors would sit here if the link left the board; on-board traces are direct.
gnss_tx, gnss_rx, pps = esp("IO17", "GNSS_RXD"), esp("IO18", "GNSS_TXD"), esp("IO42", "GNSS_PPS")
radar_cli, radar_data = esp("TXD0", "RADAR_CLI_RX"), esp("RXD0", "RADAR_DATA_TX")
sck, mosi, miso = esp("IO12", "IMU_SCK"), esp("IO11", "IMU_MOSI"), esp("IO13", "IMU_MISO")
cs_g, cs_a, imu_int = esp("IO10", "IMU_CS_GYRO"), esp("IO14", "IMU_CS_ACCEL"), esp("IO9", "IMU_INT")
st_a, st_b, st_inh = esp("IO5", "STEER_IN_A"), esp("IO6", "STEER_IN_B"), esp("IO7", "STEER_INH")
pd_a, pd_b, pd_inh = esp("IO15", "PEDAL_IN_A"), esp("IO16", "PEDAL_IN_B"), esp("IO8", "PEDAL_INH")
st_is, pd_is, was, pedpos = esp("IO1", "STEER_IS"), esp("IO2", "PEDAL_IS"), esp("IO3", "WAS"), esp("IO4", "PEDAL_POS")
wl, wr = esp("IO40", "WHEEL_L"), esp("IO41", "WHEEL_R")
can_tx, can_rx = esp("IO38", "CAN_TX"), esp("IO39", "CAN_RX")
led_a = esp("IO48", "LED_A")
d = part("Device", "LED", value="blue", footprint="LED_SMD:LED_0603_1608Metric", mpn="generic 0603 blue")
r = R("1k"); led_a += r[1]; r[2] += d["A"]; d["K"] += gnd
for p in ("IO35", "IO36", "IO37"):   # used internally by the octal PSRAM on N16R8
    ue[p] += NC
for p in ("IO45", "IO46"):           # strapping pins, left unconnected
    ue[p] += NC

# USB-C (programming / console, native USB)
jusb = part("Connector", "USB_C_Receptacle_USB2.0_16P", footprint="Connector_USB:USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal", mpn="GCT USB4105-GF-A")
dp, dm, vbus = Net("USB_DP"), Net("USB_DM"), Net("USB_VBUS")
for p in ("A6", "B6"):
    jusb[p] += dp
for p in ("A7", "B7"):
    jusb[p] += dm
for p in ("A4", "A9", "B4", "B9"):
    jusb[p] += vbus
for p in ("A1", "A12", "B1", "B12", "SH"):
    jusb[p] += gnd
for p in ("A8", "B8"):
    jusb[p] += NC
for p in ("A5", "B5"):
    r = R("5.1k"); jusb[p] += r[1]; r[2] += gnd
ul = part("Power_Protection", "USBLC6-2SC6", footprint="Package_TO_SOT_SMD:SOT-23-6", mpn="USBLC6-2SC6")
ul[1] += dp; ul[6] += dp; ul[3] += dm; ul[4] += dm; ul["VBUS"] += vbus; ul["GND"] += gnd
ue["USB_D+"] += dp; ue["USB_D-"] += dm

# BMI088 IMU (SPI, both dies on one bus)
# Footprint from the data sheet (hardware/footprints/make_bmi088.py): KiCad 10.0 does not ship one.
ui = part("Sensor_Motion", "BMI088", footprint="Furrow:BMI088_LGA-16_3x4.5mm_P0.5mm", mpn="BMI088")
ui["VDD"] += v3; ui["VDDIO"] += v3
for p in ui.get_pins("GNDA"):
    p += gnd
ui["GNDIO"] += gnd; ui["PS"] += gnd
# SDO1 (accel) and SDO2 (gyro) share MISO: each drives only while its own chip select is low.
ui["SDO1"].func = Pin.types.TRISTATE
ui["SDO2"].func = Pin.types.TRISTATE
ui["SCK/SCL"] += sck; ui["SDI/SDA"] += mosi; ui["SDO1"] += miso; ui["SDO2"] += miso
ui["~{CSB1}"] += cs_a; ui["~{CSB2}"] += cs_g; ui["INT3"] += imu_int
for p in ("INT1", "INT2", "INT4"):
    ui[p] += NC
for _ in range(2):
    c = C("100nF", C0603); c[1] += v3; c[2] += gnd

# CAN (reserved for ISOBUS / tractor work)
uc = part("Interface_CAN_LIN", "SN65HVD230", mpn="SN65HVD230DR")
uc["VCC"] += v3; uc["GND"] += gnd; uc["D"] += can_tx; uc["R"] += can_rx; uc["Vref"] += NC
r = R("10k"); r[1] += uc["Rs"]; r[2] += gnd
canh, canl = Net("CANH"), Net("CANL")
uc["CANH"] += canh; uc["CANL"] += canl
rt = R("120", mpn="generic 0603 120R (DNP unless end of bus)"); rt[1] += canh; rt[2] += canl
c = C("100nF", C0603); c[1] += v3; c[2] += gnd
j14 = conn(4, "CAN (CANH, CANL, GND, NC)", "Connector_Molex:Molex_Micro-Fit_3.0_43650-0400_1x04_P3.00mm_Horizontal")
j14[1] += canh; j14[2] += canl; j14[3] += gnd; j14[4] += NC

# ------------------------------------------------------------------ H-bridges (BTN8982TA x 4)
def half_bridge(inp, inh, out, is_net, label):
    u = part("Power_Management", "BTN8982TA", value=f"BTN8982TA {label}", mpn="BTN8982TAAUMA1")
    u[1] += gnd; u[2] += inp; u[3] += inh; u[4] += out; u[8] += out; u[7] += vact
    r = R("5.1k"); r[1] += u[5]; r[2] += gnd          # slew rate (EMC vs switching loss)
    # IS is a current-source output (I_load / kILIS). The two half-bridges of one H-bridge share
    # R_IS: only one high side conducts at a time, so the currents add without conflict.
    u[6].func = Pin.types.PASSIVE
    u[6] += Net.get(f"{is_net.name}_RAW") or Net(f"{is_net.name}_RAW")
    return u


def bridge(in_a, in_b, inh, is_net, label, jname):
    out_a, out_b = Net(f"{label}_OUT_A"), Net(f"{label}_OUT_B")
    half_bridge(in_a, inh, out_a, is_net, f"{label} A")
    half_bridge(in_b, inh, out_b, is_net, f"{label} B")
    for n in (in_a, in_b, inh):  # defined off-state while the ESP32 boots
        r = R("10k"); r[1] += n; r[2] += gnd
    raw = Net.get(f"{is_net.name}_RAW")
    r = R("1k"); r[1] += raw; r[2] += gnd             # R_IS: 0.0195 A/mV with kILIS 19.5k
    r = R("1k"); r[1] += raw; r[2] += is_net          # ADC protection series resistor
    c = C("10nF", C0603); c[1] += is_net; c[2] += gnd
    d = schottky(); d["A"] += is_net; d["K"] += v3
    j = conn(2, f"{jname} motor (Mega-Fit 2p)", "Connector_Molex:Molex_Mega-Fit_76825-0002_2x01_P5.70mm_Horizontal")
    j[1] += out_a; j[2] += out_b
    for _ in range(2):
        c = C("1uF 50V", C1206); c[1] += vact; c[2] += gnd


bridge(st_a, st_b, st_inh, st_is, "STEER", "Steering column")
bridge(pd_a, pd_b, pd_inh, pd_is, "PEDAL", "Pedal actuator")

# ------------------------------------------------------------------ machine interface outputs (low-side, fast-decay clamp)
j10 = conn(8, "Machine interface (latch, PTO, seat, beacon)", "Connector_Molex:Molex_Micro-Fit_3.0_43045-0800_2x04_P3.00mm_Horizontal")


def low_side(ctrl, supply, jp_plus, jp_minus, label):
    q = nmos_lfpak56("BUK9Y30-75B", "Nexperia BUK9Y30-75B (verify)", note=f"{label} low-side switch")
    r = R("100"); r[1] += ctrl; r[2] += q["G"]
    r = R("100k"); r[1] += q["G"]; r[2] += gnd        # gate held off while the MCU is in reset
    q["S"] += gnd
    minus = Net(f"{label}_COIL_N")
    q["D"] += minus
    j10[jp_plus] += supply; j10[jp_minus] += minus
    # TVS across the switch instead of a freewheel diode: the coil current decays in microseconds,
    # so the pedal latch and relays release fast after a stop.
    z = tvs("SMBJ33A", "Littelfuse SMBJ33A", fp="Diode_SMD:D_SMB"); z[1] += minus; z[2] += gnd


low_side(pedal_hold, vact, 1, 2, "LATCH")   # powered from VACT: either drive switch opening also drops the latch
low_side(pto, vact, 3, 4, "PTO")
low_side(seat, vact, 5, 6, "SEAT")
low_side(beeper, vbat, 7, 8, "BEACON")      # warning beacon works even while disarmed

# ------------------------------------------------------------------ sensor connectors (app domain)
def analog_in(net, jlabel, fp):
    j = conn(3, jlabel, fp)
    raw = Net(f"{net.name}_EXT")
    j[1] += v3; j[2] += raw; j[3] += gnd
    r = R("1k"); r[1] += raw; r[2] += net
    c = C("100nF", C0603); c[1] += net; c[2] += gnd


analog_in(was, "Wheel-angle sensor (3V3, sig, GND)", "Connector_Molex:Molex_Micro-Fit_3.0_43650-0300_1x03_P3.00mm_Horizontal")
analog_in(pedpos, "Pedal actuator position (3V3, wiper, GND)", "Connector_Molex:Molex_Micro-Fit_3.0_43650-0300_1x03_P3.00mm_Horizontal")
j6 = conn(4, "Wheel sensors (5V, L, R, GND)", "Connector_Molex:Molex_Micro-Fit_3.0_43650-0400_1x04_P3.00mm_Horizontal")
j6[1] += v5; j6[4] += gnd
for pin, net in ((2, wl), (3, wr)):
    ext = Net(f"{net.name}_EXT")
    j6[pin] += ext
    r = R("4.7k"); r[1] += v3; r[2] += net             # open-drain sensor pull-up to the ESP32's rail
    r = R("1k"); r[1] += ext; r[2] += net
    c = C("100pF", C0603); c[1] += net; c[2] += gnd
    e = tvs("ESD 5V", "Nexperia PESD5V0S1BL", fp="Diode_SMD:D_SOD-882"); e[1] += ext; e[2] += gnd
j7 = conn(6, "GNSS carrier (5V, GND, RXD, TXD, PPS, GND)", "Connector_JST:JST_GH_SM06B-GHS-TB_1x06-1MP_P1.25mm_Horizontal")
for pin, n in zip(range(1, 7), [v5, gnd, gnss_tx, gnss_rx, pps, gnd]):
    j7[pin] += n
j8 = conn(5, "Radar (5V, GND, CLI_RX, DATA_TX, GND)", "Connector_JST:JST_GH_SM05B-GHS-TB_1x05-1MP_P1.25mm_Horizontal")
for pin, n in zip(range(1, 6), [v5, gnd, radar_cli, radar_data, gnd]):
    j8[pin] += n

if __name__ == "__main__":
    stable_tags()
    ERC()  # results print to stdout; CI fails on any "ERC ERROR" or "ERC WARNING" line
    write_netlist(OUT / "furrow_main.net")
    n, lines = bom(OUT / "bom.csv")
    print(f"parts {n}, BOM lines {lines}, nets {len(default_circuit.get_nets())}")
