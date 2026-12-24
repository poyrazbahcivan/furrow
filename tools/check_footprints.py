"""Every footprint a board netlist references must exist in KiCad's official footprint library
(hardware/kicad_footprints.txt is the file list of gitlab.com/kicad/libraries/kicad-footprints)
or in the project library hardware/footprints/Furrow.pretty."""
import re, sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
known = {l.strip().replace(".pretty/", ":").removesuffix(".kicad_mod") for l in (root / "hardware/kicad_footprints.txt").read_text().splitlines() if l.endswith(".kicad_mod")}
known |= {f"Furrow:{p.stem}" for p in (root / "hardware/footprints/Furrow.pretty").glob("*.kicad_mod")}
bad = 0
for net in sorted(root.glob("hardware/*/*.net")):
    fps = set(re.findall(r'\(footprint "([^"]+)"\)', net.read_text()))
    missing = sorted(f for f in fps if f not in known)
    print(f"{net.relative_to(root)}: {len(fps)} footprints, {len(missing)} missing")
    for m in missing:
        print("   missing:", m)
    bad += len(missing)
sys.exit(1 if bad else 0)
