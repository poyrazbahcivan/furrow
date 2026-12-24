#!/usr/bin/env python3
"""Generates the BMI088 land pattern, which KiCad's footprint library does not ship.

Source: Bosch BMI088 data sheet, rev 1.9 (BST-BMI088-DS000-19), section 8.2 figure 11 and
section 8.5. Body 3.0 x 4.5 mm LGA-16, 7 lands per long side, 1 per short side, numbered
clockwise from pin 1 at the top right (top view).

Figure 11 gives lands of 0.675 x 0.25 mm at 0.5 mm pitch, 0.925 mm from the body centre to
the inner edge of the side lands and 1.675 mm to the inner edge of the end lands. Section 8.5:
land length = solder pin length + 0.1 mm each side (so lands reach 0.1 mm past the body:
0.925 + 0.675 = 1.600 = 1.5 + 0.1, and 1.675 + 0.675 = 2.350 = 2.25 + 0.1, which confirms the
reading), solder mask opening = land + 0.05 mm each side. It also asks for no copper on the top
layer under the part, so the footprint carries a keepout rule area.
"""
import pathlib

NAME = "BMI088_LGA-16_3x4.5mm_P0.5mm"
BODY_W, BODY_L = 3.0, 4.5
LAND_L, LAND_W, PITCH = 0.675, 0.25, 0.5
SIDE_INNER, END_INNER = 0.925, 1.675
MASK = 0.05 / 2  # KiCad solder_mask_margin is per side

side_x = SIDE_INNER + LAND_L / 2      # 1.2625
end_y = END_INNER + LAND_L / 2        # 2.0125


def pads():
    out = []
    for i in range(7):                # pins 1..7: right side, top to bottom (KiCad y grows down)
        out.append((1 + i, side_x, -1.5 + PITCH * i, LAND_L, LAND_W))
    out.append((8, 0.0, end_y, LAND_W, LAND_L))
    for i in range(7):                # pins 9..15: left side, bottom to top
        out.append((9 + i, -side_x, 1.5 - PITCH * i, LAND_L, LAND_W))
    out.append((16, 0.0, -end_y, LAND_W, LAND_L))
    return out


def f(v):
    return f"{v:.4f}".rstrip("0").rstrip(".")


def rect(x0, y0, x1, y1, layer, width):
    return (f'  (fp_rect (start {f(x0)} {f(y0)}) (end {f(x1)} {f(y1)}) '
            f'(stroke (width {width}) (type solid)) (fill none) (layer "{layer}"))')


def build():
    hw, hl = BODY_W / 2, BODY_L / 2
    cy_x, cy_y = side_x + LAND_L / 2 + 0.25, end_y + LAND_L / 2 + 0.25
    L = [f'(footprint "{NAME}"',
         '  (version 20240108) (generator "furrow_make_bmi088") (layer "F.Cu")',
         '  (descr "Bosch BMI088 LGA-16 3.0x4.5 mm, land pattern from data sheet rev 1.9 section 8.2")',
         '  (tags "BMI088 LGA-16 Bosch IMU")',
         '  (attr smd)',
         f'  (property "Reference" "REF**" (at 0 {f(-cy_y - 0.8)} 0) (layer "F.SilkS") '
         '(effects (font (size 0.8 0.8) (thickness 0.12))))',
         f'  (property "Value" "{NAME}" (at 0 {f(cy_y + 0.8)} 0) (layer "F.Fab") '
         '(effects (font (size 0.8 0.8) (thickness 0.12))))',
         rect(-hw, -hl, hw, hl, "F.Fab", 0.1),
         f'  (fp_line (start {f(hw - 0.6)} {f(-hl)}) (end {f(hw)} {f(-hl + 0.6)}) '
         '(stroke (width 0.1) (type solid)) (layer "F.Fab"))',
         rect(-cy_x, -cy_y, cy_x, cy_y, "F.CrtYd", 0.05)]
    # silkscreen: corner ticks clear of the lands, plus a pin 1 dot
    s = 0.12
    gx, gy = hw + 0.15, hl + 0.15
    for sx in (-1, 1):
        for sy in (-1, 1):
            L.append(f'  (fp_line (start {f(sx * gx)} {f(sy * gy)}) (end {f(sx * (gx - 0.5))} {f(sy * gy)}) '
                     f'(stroke (width {s}) (type solid)) (layer "F.SilkS"))')
    L.append(f'  (fp_circle (center {f(side_x + 0.75)} {f(-1.5 - 0.45)}) (end {f(side_x + 0.85)} {f(-1.5 - 0.45)}) '
             f'(stroke (width {s}) (type solid)) (fill solid) (layer "F.SilkS"))')
    for n, x, y, w, h in pads():
        L.append(f'  (pad "{n}" smd rect (at {f(x)} {f(y)}) (size {f(w)} {f(h)}) '
                 f'(layers "F.Cu" "F.Paste" "F.Mask") (solder_mask_margin {f(MASK)}))')
    # data sheet: no vias, tracks or other copper on the top layer under the sensor
    kx, ky = side_x - LAND_L / 2 - 0.1, end_y - LAND_L / 2 - 0.1
    L.append('  (zone (net 0) (net_name "") (layer "F.Cu") (name "BMI088 no-copper") (hatch edge 0.3)')
    L.append('    (connect_pads (clearance 0)) (min_thickness 0.25)')
    L.append('    (keepout (tracks not_allowed) (vias not_allowed) (pads allowed) (copperpour not_allowed) (footprints allowed))')
    L.append('    (fill (thermal_gap 0.5) (thermal_bridge_width 0.5))')
    L.append(f'    (polygon (pts (xy {f(-kx)} {f(-ky)}) (xy {f(kx)} {f(-ky)}) (xy {f(kx)} {f(ky)}) (xy {f(-kx)} {f(ky)}))))')
    L.append(')')
    return "\n".join(L) + "\n"


if __name__ == "__main__":
    out = pathlib.Path(__file__).resolve().parent / "Furrow.pretty" / f"{NAME}.kicad_mod"
    out.parent.mkdir(exist_ok=True)
    out.write_text(build())
    print("wrote", out)
