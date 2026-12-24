"""Shared SKiDL setup and parts for the Furrow boards.

Library parts come from KiCad's official symbol library (third_party/kicad-symbols, KiCad 10
format), so pin numbers match the vendor datasheets as the KiCad librarians verified them.
Parts without a library symbol are modelled as connectors to daughterboards (radio, GNSS, radar)
or as small custom parts whose pad numbers follow the named KiCad footprint.
"""
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
os.environ.setdefault("XDG_DATA_HOME", str(ROOT / ".xdg/data"))
os.environ.setdefault("XDG_CONFIG_HOME", str(ROOT / ".xdg/config"))
os.environ.setdefault("XDG_CACHE_HOME", str(ROOT / ".xdg/cache"))
for _v in ("KICAD_SYMBOL_DIR", "KICAD10_SYMBOL_DIR"):
    os.environ.setdefault(_v, str(ROOT / "third_party/kicad-symbols"))

from skidl import *  # noqa: E402,F401,F403
from skidl import Pin  # noqa: E402

set_default_tool(KICAD10)
lib_search_paths[KICAD10] = [str(ROOT / "third_party/kicad-symbols")]

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
C1206 = "Capacitor_SMD:C_1206_3216Metric"

_r = Part("Device", "R", dest=TEMPLATE, footprint=R0603)
_c = Part("Device", "C", dest=TEMPLATE, footprint=C0603)


def R(value, mpn=""):
    p = _r(value=value)
    p.fields["MPN"] = mpn or f"generic 0603 1% {value}"
    return p


def C(value, fp=C0603, mpn=""):
    p = _c(value=value, footprint=fp)
    p.fields["MPN"] = mpn or f"generic X7R {value}"
    return p


def part(lib, name, value=None, footprint=None, mpn="", note=""):
    kw = {}
    if footprint:
        kw["footprint"] = footprint
    p = Part(lib, name, **kw)
    if value:
        p.value = value
    p.fields["MPN"] = mpn or name
    if note:
        p.fields["Note"] = note
    return p


def custom(name, ref, pins, footprint, value=None, mpn="", note=""):
    """pins: list of (number, name, type) with type in {'in','out','bidir','pwr_in','pwr_out','passive'}."""
    t = {"in": Pin.types.INPUT, "out": Pin.types.OUTPUT, "bidir": Pin.types.BIDIR,
         "pwr_in": Pin.types.PWRIN, "pwr_out": Pin.types.PWROUT, "passive": Pin.types.PASSIVE}
    tmpl = Part(tool=SKIDL, name=name, ref_prefix=ref, dest=TEMPLATE, footprint=footprint,
                pins=[Pin(num=n, name=nm, func=t[ty]) for n, nm, ty in pins])
    p = tmpl(value=value or name)
    p.fields["MPN"] = mpn or name
    if note:
        p.fields["Note"] = note
    return p


def nmos_lfpak56(value, mpn, note=""):
    """N-MOSFET in LFPAK56 (KiCad Package_TO_SOT_SMD:LFPAK56): pads 1-3 source, 4 gate, 5 drain."""
    q = custom("NMOS_LFPAK56", "Q", [(1, "S", "passive"), (2, "S", "passive"), (3, "S", "passive"),
                                     (4, "G", "in"), (5, "D", "passive")],
               "Package_TO_SOT_SMD:LFPAK56", value=value, mpn=mpn, note=note)
    return q


def conn(n, value, footprint="", rows=1):
    name = f"Conn_01x{n:02d}" if rows == 1 else f"Conn_02x{n // 2:02d}_Odd_Even"
    p = Part("Connector_Generic", name, footprint=footprint)
    p.value = value
    p.fields["MPN"] = value
    return p


def tvs(value, mpn, fp="Diode_SMD:D_SMC"):
    p = Part("Device", "D_TVS", footprint=fp)
    p.value = value
    p.fields["MPN"] = mpn
    return p


def schottky(value="BAT54", mpn="BAT54", fp="Package_TO_SOT_SMD:SOT-23"):
    p = Part("Device", "D_Schottky", footprint=fp)
    p.value = value
    p.fields["MPN"] = mpn
    return p


def stable_tags():
    """SKiDL gives untagged parts random tags, and KiCad timestamps derive from them. Tag each part
    with its reference so regenerated netlists are byte-identical (CI checks they are committed)."""
    for p in default_circuit.parts:
        p.tag = p.ref


def write_netlist(path):
    """KiCad netlist without the generation timestamp, so the file only changes when the circuit does."""
    import re as _re
    generate_netlist(file_=str(path), tool=KICAD)
    text = Path(path).read_text()
    Path(path).write_text(_re.sub(r'\(date "[^"]*"\)', '(date "generated")', text, count=1))


def bom(path):
    """Grouped BOM: one line per (value, footprint, MPN)."""
    import csv
    groups = {}
    for p in default_circuit.parts:
        key = (str(p.value), str(p.footprint or ""), p.fields.get("MPN", ""), p.fields.get("Note", ""))
        groups.setdefault(key, []).append(p.ref)
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Qty", "References", "Value", "Footprint", "MPN", "Note"])
        for (v, fp, mpn, note), refs in sorted(groups.items(), key=lambda kv: kv[1][0]):
            w.writerow([len(refs), " ".join(sorted(refs, key=lambda r: (r.rstrip("0123456789"), int("0" + "".join(c for c in r if c.isdigit()))))), v, fp, mpn, note])
    return sum(len(r) for r in groups.values()), len(groups)
