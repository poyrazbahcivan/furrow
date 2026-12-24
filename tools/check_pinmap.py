"""Cross-check firmware pin maps against the main-board netlist: every pin the firmware drives or
reads must land on the net the hardware design intends. Run after editing either side."""
import re, sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
net_text = (root / "hardware/main-board/furrow_main.net").read_text()
remote_text = (root / "hardware/remote/furrow_remote.net").read_text()


def sexpr(text):
    """Minimal s-expression parser (KiCad netlists): returns nested lists of strings."""
    tokens = re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+', text)
    stack, cur = [], []
    for t in tokens:
        if t == "(":
            stack.append(cur)
            cur = []
        elif t == ")":
            done, cur = cur, stack.pop()
            cur.append(done)
        else:
            cur.append(t[1:-1] if t.startswith('"') else t)
    return cur[0]


def find(node, key):
    return [c for c in node if isinstance(c, list) and c and c[0] == key]


def load(text, prefix=""):
    tree = sexpr(text)
    for comp in find(find(tree, "components")[0], "comp"):
        values[prefix + find(comp, "ref")[0][1]] = find(comp, "value")[0][1]
    for net in find(find(tree, "nets")[0], "net"):
        name = find(net, "name")[0][1].lstrip("/")
        for node in find(net, "node"):
            pad_net[(prefix + find(node, "ref")[0][1], find(node, "pin")[0][1])] = name


pad_net, values = {}, {}
load(net_text)
load(remote_text, "remote:")


def ref_of(value_prefix, board=""):
    for ref, val in values.items():
        if val.startswith(value_prefix) and ref.startswith(board) and (board or ":" not in ref):
            return ref
    sys.exit(f"no component with value {value_prefix}")


def pads_by_name(lib, symbol):
    """Pin name -> pad number from KiCad's own symbol (the same source the netlist used)."""
    sys.path.insert(0, str(root / "hardware"))
    import lib as hw  # noqa: F401  (sets library paths)
    from skidl import Part, TEMPLATE
    p = Part(lib, symbol, dest=TEMPLATE)
    return {pin.name: str(pin.num) for pin in p.pins}


errors = 0


def expect(ref, pad, net, what):
    global errors
    got = pad_net.get((ref, pad))
    ok = got == net
    errors += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what:28s} {ref}.{pad:>3s} -> {got} (expected {net})")


# ---- STM32 safety MCU (firmware/safety-stm32g0/src/board.h)
stm = ref_of("STM32G071")
spads = pads_by_name("MCU_ST_STM32G0", "STM32G071KBUxN")
spads.update({"PA11": spads["PA9/PA11"], "PA12": spads["PA10/PA12"]})
hdr = (root / "firmware/safety-stm32g0/src/board.h").read_text()
want = {"P_LINK_TX": "LINK_S2A", "P_LINK_RX": "LINK_A2S", "P_LORA_SCK": "LORA_SCK", "P_LORA_MISO": "LORA_MISO",
        "P_LORA_MOSI": "LORA_MOSI", "P_LORA_NSS": "LORA_NSS", "P_LORA_BUSY": "LORA_BUSY", "P_LORA_DIO1": "LORA_DIO1",
        "P_LORA_NRST": "LORA_NRST", "P_I2C_SCL": "I2C_SCL", "P_I2C_SDA": "I2C_SDA", "P_VSENSE": "VSENSE",
        "P_ESTOP_A": "ESTOP_A", "P_ESTOP_B": "ESTOP_B", "P_BUMPER": "BUMPER", "P_RESET": "RESET_BTN",
        "P_FB_A": "FB_A", "P_FB_B": "FB_B", "P_DRIVE_A": "DRIVE_A", "P_DRIVE_B": "DRIVE_B",
        "P_PEDAL_HOLD": "PEDAL_HOLD", "P_PTO": "PTO", "P_SEAT_EMU": "SEAT_EMU", "P_BEEPER": "BEEPER", "P_LED": "LED_S"}
for macro, net in want.items():
    m = re.search(rf"#define {macro} PIN\((\d), (\d+)\)", hdr)
    port, num = int(m.group(1)), int(m.group(2))
    pin_name = f"P{'ABCD'[port]}{num}"
    expect(stm, spads[pin_name], net, f"{macro} ({pin_name})")

# ---- Handheld remote (firmware/remote/src/board.h)
rstm = ref_of("STM32G071", "remote:")
rhdr = (root / "firmware/remote/src/board.h").read_text()
for macro, net in {"P_LORA_SCK": "LORA_SCK", "P_LORA_MISO": "LORA_MISO", "P_LORA_MOSI": "LORA_MOSI", "P_LORA_NSS": "LORA_NSS",
                   "P_LORA_BUSY": "LORA_BUSY", "P_LORA_DIO1": "LORA_DIO1", "P_LORA_NRST": "LORA_NRST", "P_VSENSE": "VSENSE",
                   "P_ESTOP_NC": "ESTOP_NC", "P_ESTOP_NO": "ESTOP_NO", "P_ARM": "ARM", "P_DEADMAN": "DEADMAN",
                   "P_PAUSE": "PAUSE", "P_RESUME": "RESUME", "P_LED": "LED", "P_VIBRATE": "VIBRATE"}.items():
    m = re.search(rf"#define {macro} PIN\((\d), (\d+)\)", rhdr)
    pin_name = f"P{'ABCD'[int(m.group(1))]}{m.group(2)}"
    expect(rstm, spads[pin_name], net, f"remote {macro} ({pin_name})")

# ---- ESP32-S3 application MCU (firmware/app-esp32s3/src/board.hpp)
esp = ref_of("ESP32-S3")
epads = pads_by_name("RF_Module", "ESP32-S3-WROOM-1")
cpp = (root / "firmware/app-esp32s3/src/board.hpp").read_text()
consts = {k: int(v) for k, v in re.findall(r"(k\w+) = (\d+)", cpp)}
want = {"kGnssTx": "GNSS_RXD", "kGnssRx": "GNSS_TXD", "kGnssPps": "GNSS_PPS", "kLinkTx": "LINK_A2S", "kLinkRx": "LINK_S2A",
        "kRadarTx": "RADAR_CLI_RX", "kRadarRx": "RADAR_DATA_TX", "kImuSck": "IMU_SCK", "kImuMosi": "IMU_MOSI",
        "kImuMiso": "IMU_MISO", "kImuCsGyro": "IMU_CS_GYRO", "kImuCsAccel": "IMU_CS_ACCEL", "kImuInt": "IMU_INT",
        "kSteerInA": "STEER_IN_A", "kSteerInB": "STEER_IN_B", "kSteerInh": "STEER_INH", "kPedalInA": "PEDAL_IN_A",
        "kPedalInB": "PEDAL_IN_B", "kPedalInh": "PEDAL_INH", "kSteerIs": "STEER_IS", "kPedalIs": "PEDAL_IS",
        "kWheelAngle": "WAS", "kPedalPos": "PEDAL_POS", "kWheelL": "WHEEL_L", "kWheelR": "WHEEL_R", "kLed": "LED_A"}
for const, net in want.items():
    gpio = consts[const]
    pin_name = {43: "TXD0", 44: "RXD0", 19: "USB_D-", 20: "USB_D+"}.get(gpio, f"IO{gpio}")
    expect(esp, epads[pin_name], net, f"{const} (GPIO{gpio})")
# ADC-capable pins: analog inputs must be on ADC1 (GPIO1..10), ADC2 is unusable with Wi-Fi on.
for const in ("kSteerIs", "kPedalIs", "kWheelAngle", "kPedalPos"):
    ok = 1 <= consts[const] <= 10
    errors += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {const} on ADC1 (GPIO{consts[const]})")

# No signal net may carry two MCU pins of the same MCU (catches accidental merges).
for mcu in (stm, esp, rstm):
    seen = {}
    for (ref, pad), net in pad_net.items():
        if ref == mcu and net not in ("GND", "+3V3", "+3V3_SAFE", "__NOCONNECT") and not net.startswith("N$"):
            seen.setdefault(net, []).append(pad)
    for net, pads in seen.items():
        if len(pads) > 1:
            errors += 1
            print(f"FAIL {values[mcu]}: net {net} on pads {pads}")
print(f"{errors} problems in total")
sys.exit(1 if errors else 0)
