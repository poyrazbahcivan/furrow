# 0009. Circuits as code

**Context.** Schematics drawn by hand drift from firmware pin maps and are hard to review in a pull request.

**Decision.** Each board is a SKiDL Python file using KiCad 10's official symbols. It runs ERC and writes a KiCad netlist and BOM. `tools/check_pinmap.py` checks every firmware pin define against the netlist; `tools/check_footprints.py` checks every footprint exists.

**Consequences.** ERC caught a silent short on its first run (LIS3DH SDO alternate name merged I2C_SDA into the safe rail). PCB layout still happens in KiCad from the netlist.

**Status.** Accepted. Layout pending a KiCad install on the build machine.
