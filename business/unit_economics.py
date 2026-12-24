#!/usr/bin/env python3
"""Furrow kit cost model at 1, 100 and 1000 units. Writes business/unit-economics.md.

Every line carries a source. "quote" lines come from a distributor listing found on 2026-12-24
(search snapshots, so re-check before ordering). "estimate" lines have no listing yet and are
design-team estimates; they are the first thing to replace with real quotes.
Retail prices are proposals for Poyraz to decide, not published prices.
"""
GBP_USD = 1.27  # assumption, 2026-12-24

# name, qty per kit, (unit cost at 1, 100, 1000 kits), basis, source
KIT = [
    ("UM982 dual-antenna RTK module", 1, (188, 158, 130), "quote / estimate at 1000", "DigiKey marketplace: ~$188 at 5, ~$158 at 250; 1000 is a quote to request"),
    ("GNSS antenna, multiband helical", 2, (40, 30, 22), "estimate", "No single listing; Holybro UM982 kit with 2 antennas lists $251-359"),
    ("IWR6843AOP 60 GHz radar module", 1, (178.8, 150, 147), "quote", "DigiKey $178.80 (AOPEVM); ichome $150 at 1, $147 at 1000"),
    ("ESP32-S3-WROOM-1-N16R8", 1, (5.85, 4.5, 4.08), "quote", "Findchips distributor range $5.85 to $4.08"),
    ("STM32G071KBU6", 1, (2.77, 2.0, 1.78), "quote", "LCSC C529350"),
    ("BMI088 IMU", 1, (10.22, 7.21, 7.0), "quote", "LCSC C194919"),
    ("BTS7004-1EPP high-side switch", 2, (1.5, 0.95, 0.79), "quote at 1000 / estimate", "LCSC C534825 ~$0.79 at 1000+"),
    ("BTN8982TA half bridge", 4, (3.89, 2.45, 2.3), "quote", "LCSC C74175 $3.89 at 1, $2.45 at 100"),
    ("SX1262 module (E22-900M22S)", 1, (6.6, 4.63, 4.3), "quote", "LCSC C411293"),
    ("Other main-board parts (passives, regulators, connectors)", 1, (45, 30, 22), "estimate", "71-line BOM, remaining lines"),
    ("Main board PCB, 4 layer", 1, (25, 8, 4), "estimate", ""),
    ("Main board assembly", 1, (40, 12, 6), "estimate", ""),
    ("Pedal actuator, 100 mm, 200 N, pot feedback", 1, (130.07 * GBP_USD, 124.87 * GBP_USD, 110), "quote / estimate at 1000", "RS UK Actuonix L16-100-150-12-P, GBP 130.07 at 1, 124.87 at 5-9"),
    ("Steering column motor, worm gear + encoder", 1, (150, 110, 80), "estimate", "No torque-rated listing found; spec is a design target until torque is measured"),
    ("Pedal latch, seat and PTO relays", 1, (30, 20, 15), "estimate", ""),
    ("Wiring harness and connectors", 1, (40, 25, 18), "estimate", ""),
    ("Brackets and gear set (cad/, 7 parts)", 1, (60, 30, 18), "estimate", "6061 plate, laser cut; machined gear pair"),
    ("Enclosure, IP65", 1, (25, 15, 10), "estimate", ""),
    ("Antenna bar and rear mast bracket", 1, (30, 18, 12), "estimate", ""),
    ("Front bumper switch assembly", 1, (25, 15, 10), "estimate", ""),
    ("Handheld remote (board, LiPo, e-stop, case, radio)", 1, (52, 35, 26), "estimate", "radio from LCSC quote, rest estimated"),
]
BASE = [
    ("UM980 or UM982 module (base)", 1, (188, 158, 130), "quote / estimate", "same module as the kit"),
    ("Survey antenna", 1, (60, 45, 35), "estimate", ""),
    ("FBS-1 board (ESP32-S3, USB-C power)", 1, (35, 18, 12), "estimate", "19 parts, hardware/base-station"),
    ("Enclosure, mast mount, cable", 1, (30, 20, 14), "estimate", ""),
]
ELECTRONICS = {"UM982 dual-antenna RTK module", "GNSS antenna, multiband helical", "ESP32-S3-WROOM-1-N16R8", "STM32G071KBU6",
               "BMI088 IMU", "BTS7004-1EPP high-side switch", "BTN8982TA half bridge", "SX1262 module (E22-900M22S)",
               "Other main-board parts (passives, regulators, connectors)", "Main board PCB, 4 layer", "Main board assembly",
               "Enclosure, IP65", "Handheld remote (board, LiPo, e-stop, case, radio)"}

# Proposed retail (decision pending) and assumptions
RETAIL = {"Full kit": 1999, "Electronics kit": 899, "Base station": 449}
FULFILMENT = 0.08      # packaging, shipping in, returns reserve (assumption)
PLATFORM_FEE = 0.15    # campaign or store fee (assumption; check the platform's current terms)

# Cost-down steps at 1000 units: (name, line it replaces, cost now, cost after, what must be proven first).
# "After" figures are estimates with no quote yet; each needs one before it counts.
COST_DOWN = [
    ("Single-antenna RTK option", "UM982 module and one of two antennas", 130 + 22, 90,
     "UM980-class module (estimate $90, request a quote). Heading then comes from motion and the IMU, so the "
     "mower must drive forward a few metres before mowing, and heading under canopy degrades. Prove it in the "
     "Monte Carlo suite with GNSS heading disabled before offering it."),
    ("In-house pedal actuator", "Actuonix L16-100", 110, 40,
     "12 V gearmotor, lead screw and potentiometer in a printed or cast housing. Needs a 50,000-cycle life test, "
     "IP rating and the same 200 N at the toe."),
    ("Steering motor direct from a maker", "Steering column motor", 80, 55,
     "Order to the measured column torque (open item in docs/STATUS.md). Quote at MOQ from a gearmotor maker."),
    ("Stamped brackets", "Brackets and gear set", 18, 10,
     "Only after the cad/ parts have fitted a real D170 and at least one other model; tooling cost to quote."),
]
RADAR_LINE = 147  # IWR6843AOP at 1000


def cost(lines, i, only=None):
    return sum(q * c[i] for n, q, c, *_ in lines if only is None or n in only)

def main():
    out = ["# Unit economics", "",
           "Generated by `business/unit_economics.py` on 2026-12-24. Quotes are distributor listings seen that day;",
           "estimates have no listing yet. Retail prices are proposals, not decisions. USD; GBP at "
           f"{GBP_USD}.", ""]
    kits = {"Full kit": (KIT, None), "Electronics kit": (KIT, ELECTRONICS), "Base station": (BASE, None)}
    out += ["## Cost of goods", "", "| Product | 1 unit | 100 units | 1000 units | Proposed retail | Gross margin at 1000 |", "|---|---|---|---|---|---|"]
    for name, (lines, only) in kits.items():
        c = [cost(lines, i, only) for i in range(3)]
        r = RETAIL[name]
        net = r * (1 - PLATFORM_FEE) - c[2] * (1 + FULFILMENT)
        out.append(f"| {name} | ${c[0]:,.0f} | ${c[1]:,.0f} | ${c[2]:,.0f} | ${r:,} | {net / r:.0%} |")
    out += ["", f"Margin is after a {PLATFORM_FEE:.0%} platform fee and {FULFILMENT:.0%} fulfilment allowance (both assumptions).", ""]
    full1000 = cost(KIT, 2)
    quoted = sum(q * c[2] for n, q, c, basis, _ in KIT if basis.startswith("quote"))
    out += [f"At 1000 kits, {quoted / full1000:.0%} of the full-kit cost is backed by a listing; the rest is estimated.", "",
            "## Full kit, line by line", "", "| Item | Qty | 1 | 100 | 1000 | Basis | Source |", "|---|---|---|---|---|---|---|"]
    for n, q, c, basis, src in KIT:
        out.append(f"| {n} | {q} | ${c[0]:,.2f} | ${c[1]:,.2f} | ${c[2]:,.2f} | {basis} | {src} |")
    out += ["", "## Base station, line by line", "", "| Item | Qty | 1 | 100 | 1000 | Basis |", "|---|---|---|---|---|---|"]
    for n, q, c, basis, _ in BASE:
        out.append(f"| {n} | {q} | ${c[0]:,.2f} | ${c[1]:,.2f} | ${c[2]:,.2f} | {basis} |")
    top = sorted(KIT, key=lambda l: -l[1] * l[2][2])[:3]
    out += ["", "## Where the money is", "",
            "The three largest lines at 1000 units: " + ", ".join(f"{n} (${q * c[2]:,.0f})" for n, q, c, *_ in top) + ".",
            "They set the cost-down roadmap (`business/cost-down.md`).", ""]
    open("business/unit-economics.md", "w").write("\n".join(out))
    open("business/cost-down.md", "w").write(cost_down())
    print("\n".join(out[5:12]))

def cost_down():
    full = cost(KIT, 2)
    out = ["# Cost-down roadmap", "",
           "Generated by `business/unit_economics.py`. Starting point: full kit at 1000 units, "
           f"${full:,.0f} (`business/unit-economics.md`). The three largest lines are the radar, the RTK module "
           "and the pedal actuator. Every \"after\" figure is an estimate; none counts until it has a quote and "
           "the proof listed next to it.", "",
           "## Steps", "", "| Step | Replaces | Now | After | Saving |", "|---|---|---|---|---|"]
    saved = 0
    for name, repl, now, after, _ in COST_DOWN:
        saved += now - after
        out.append(f"| {name} | {repl} | ${now:,} | ${after:,} | ${now - after:,} |")
    pro = full - saved
    core = pro - RADAR_LINE
    out += ["", f"All four steps: ${saved:,} off, full kit ${pro:,.0f}.", ""]
    out += ["## What each step needs first", ""]
    for name, _, _, _, proof in COST_DOWN:
        out += [f"**{name}.** {proof}", ""]
    out += ["## Two tiers", "",
            f"With the steps above, a Pro kit (radar, single antenna; dual antenna stays an option at about $62 more) costs about ${pro:,.0f} and a Core kit "
            f"without the radar about ${core:,.0f}.",
            "",
            "The radar is not in the safety path: the bumper, the e-stops and the dead-man remote are. "
            "Without it the mower stops on contact instead of steering around an obstacle. Core is therefore "
            "only for attended use in a fenced yard, and the Monte Carlo suite must show its stop behaviour "
            "with the radar disabled before Core is offered.", "",
            "| Tier | Cost at 1000, after steps | Proposed retail | Gross margin |", "|---|---|---|---|"]
    for tier, c, r in (("Pro", pro, 1999), ("Core", core, 1499)):
        net = r * (1 - PLATFORM_FEE) - c * (1 + FULFILMENT)
        out.append(f"| {tier} | ${c:,.0f} | ${r:,} | {net / r:.0%} |")
    out += ["", "Core retail is a proposal like the others. Same fee and fulfilment assumptions as the unit "
            "economics.", "",
            "## Order of work", "",
            "1. Measure the D170 (column torque, pedal force); it unblocks the motor and actuator steps.",
            "2. Run the single-antenna and no-radar variants in the Monte Carlo suite.",
            "3. Request quotes: UM980 at 1000, gearmotor at MOQ, bracket tooling.",
            "4. Build and life-test the in-house actuator.", ""]
    return "\n".join(out)


if __name__ == "__main__":
    main()
