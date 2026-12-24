#!/usr/bin/env python3
"""Performance level estimate for the Furrow e-stop function (ISO 13849-1 simplified method).

Every input below is an ASSUMPTION with its source class stated. Replace each with manufacturer
data before any claim, and confirm the whole calculation in SISTEMA. Run:
    python3 tools/pl_estimate.py            (prints the table used in docs/safety/pl-estimate.md)

Channel structure after the hardware gate (hardware/README.md):
  Ch1: e-stop NC contact -> 74LVC1G08 gate -> BTS7004 B           (no software in the path)
  Ch2: e-stop NO contact -> STM32G071 supervisor -> BTS7004 A
The supervisor reads both contacts (cross monitoring) and reads VMID / VACT (output feedback,
weld test before every arm).
"""
from dataclasses import dataclass

HOURS_PER_YEAR = 8760


@dataclass
class Element:
    name: str
    mttfd_y: float        # mean time to dangerous failure, years
    dc: float             # diagnostic coverage, 0..1
    basis: str            # where the number comes from


def electronic(fit: float, dangerous_fraction: float = 0.5) -> float:
    """MTTFd in years from a failure rate in FIT (failures per 1e9 h) and a dangerous fraction."""
    return 1e9 / (fit * dangerous_fraction) / HOURS_PER_YEAR


def mechanical(b10d: float, ops_per_year: float) -> float:
    """MTTFd = B10d / (0.1 * n_op), ISO 13849-1 Annex C."""
    return b10d / (0.1 * ops_per_year)


# Use profile: a mowing season of 30 weeks, 3 sessions a week, 4 e-stop operations a session
# (including the deliberate pre-start test), so about 360 operations a year.
N_OP = 30 * 3 * 4

CH1 = [
    Element("E-stop NC contact", mechanical(100_000, N_OP), 0.90,
            "B10d 100,000 (typical for e-stop contact blocks, assumed); cross-monitored by the supervisor"),
    Element("Input network (2x 1k, 10k, 100 nF)", electronic(2.0, 0.2), 0.90,
            "passives, about 2 FIT total, mostly safe (open = stop); covered by cross monitoring"),
    Element("74LVC1G08 gate", electronic(10, 0.5), 0.90,
            "small logic, 10 FIT assumed; stuck-high caught by the weld test before every arm"),
    Element("BTS7004 B", electronic(50, 0.5), 0.90,
            "smart high-side switch, 50 FIT assumed, short (weld) = dangerous; weld test via VACT"),
]
CH2 = [
    Element("E-stop NO contact", mechanical(100_000, N_OP), 0.90,
            "same contact block, diverse contact type; cross-monitored"),
    Element("Input network", electronic(2.0, 0.2), 0.90, "as channel 1"),
    Element("STM32G071 supervisor", electronic(100, 0.5), 0.60,
            "MCU, 100 FIT assumed; independent watchdog only (DC low), conservative"),
    Element("BTS7004 A", electronic(50, 0.5), 0.90, "as BTS7004 B; weld test via VMID"),
]


def channel_mttfd(ch):
    return 1.0 / sum(1.0 / e.mttfd_y for e in ch)


def dc_avg(elements):
    num = sum(e.dc / e.mttfd_y for e in elements)
    den = sum(1.0 / e.mttfd_y for e in elements)
    return num / den


def band_mttfd(y):
    # ISO 13849-1: each channel capped at 100 years for the estimate.
    if y < 3: return "not allowed"
    if y < 10: return "low"
    if y < 30: return "medium"
    return "high"


def band_dc(dc):
    if dc < 0.60: return "none"
    if dc < 0.90: return "low"
    if dc < 0.99: return "medium"
    return "high"


# Common cause failure measures (ISO 13849-1 Annex F); points claimed only where done or designed in.
CCF = [
    ("Separation: safety domain on its own regulator and ground return, its own connectors", 15, True),
    ("Diversity: NC versus NO contacts; hardware gate versus software in the two channels", 20, True),
    ("Design: overvoltage, overcurrent and reverse protection on the supply (TVS, ideal diode, fuse)", 15, True),
    ("Assessment: FMEA of the stop chain (docs/safety/fmea.md)", 5, True),
    ("Competence: designer training in safety design", 5, False),
    ("Environment: EMC immunity test of the board (ISO 14982 / IEC 61000-4)", 25, False),
    ("Environment: temperature, vibration and humidity test of the enclosure", 10, False),
]


def main():
    m1 = min(channel_mttfd(CH1), 100.0)
    m2 = min(channel_mttfd(CH2), 100.0)
    # Symmetrisation of two different channels (ISO 13849-1 Annex D, formula D.2).
    m = (2.0 / 3.0) * (m1 + m2 - 1.0 / (1.0 / m1 + 1.0 / m2))
    dc = dc_avg(CH1 + CH2)
    ccf_now = sum(p for _, p, done in CCF if done)
    ccf_all = sum(p for _, p, _ in CCF)

    print("| Element | MTTFd (years) | DC | Basis |")
    print("|---|---|---|---|")
    for tag, ch in (("Ch1", CH1), ("Ch2", CH2)):
        for e in ch:
            print(f"| {tag}: {e.name} | {e.mttfd_y:,.0f} | {e.dc:.0%} | {e.basis} |")
    print()
    print(f"Channel 1 MTTFd: {channel_mttfd(CH1):,.0f} y (capped {m1:.0f} y)")
    print(f"Channel 2 MTTFd: {channel_mttfd(CH2):,.0f} y (capped {m2:.0f} y)")
    print(f"Symmetrised MTTFd: {m:.0f} y -> {band_mttfd(m)}")
    print(f"DCavg: {dc:.1%} -> {band_dc(dc)}")
    print(f"CCF score: {ccf_now} now, {ccf_all} after the planned tests (65 needed)")
    ok = band_mttfd(m) == "high" and band_dc(dc) in ("low", "medium", "high")
    verdict = "PL d" if ok and ccf_now >= 65 else ("PL d once CCF reaches 65" if ok else "below PL d")
    print(f"Category 3 estimate: {verdict}")


if __name__ == "__main__":
    main()
