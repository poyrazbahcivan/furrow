#!/usr/bin/env python3
"""Furrow mechanical parts, parametric (CadQuery). Writes STEP (for machining), STL (for printing
prototypes) and SVG drawings to cad/out/.

Dimensions marked MEASURE are D170 design targets: measure the machine and change them here.
Units: millimetres.

  .venv/bin/python cad/furrow_cad.py
"""
import math
from pathlib import Path

import cadquery as cq

OUT = Path(__file__).resolve().parent / "out"
OUT.mkdir(exist_ok=True)

# ------------------------------------------------------------------ parameters
COLUMN_D = 19.05          # MEASURE: steering column outer diameter (3/4 in assumed)
GEAR_TEETH, PINION_TEETH, MODULE = 60, 15, 1.5   # 4:1 reduction from motor to column
GEAR_W = 10.0
CLAMP_BOLT = 6.4          # M6 clearance
MOTOR_FLANGE_BC, MOTOR_BOSS = 31.0, 22.0   # MEASURE: motor mounting bolt circle and boss (worm gearmotor class)
PLATE_T = 5.0             # aluminium 6061-T6 plate
PEDAL_STROKE = 100.0      # actuator stroke (Actuonix L16-100)
ACT_RETRACTED = 168.0     # pin-to-pin length retracted (L16-100 datasheet value; check the part)
ANTENNA_BASELINE = 1000.0
TUBE = 25.4               # antenna bar: 1 in square aluminium tube


def gear(teeth, module, width, bore):
    """Simplified spur gear: trapezoidal teeth on the pitch circle (good for print prototypes;
    machine with a proper involute cutter from the same module and tooth count)."""
    rp = module * teeth / 2
    ra, rf = rp + module, rp - 1.25 * module
    pts = []
    for i in range(teeth):
        a0 = 2 * math.pi * i / teeth
        da = 2 * math.pi / teeth
        for frac, r in ((0.0, rf), (0.15, rf), (0.30, ra), (0.55, ra), (0.70, rf)):
            a = a0 + frac * da
            pts.append((r * math.cos(a), r * math.sin(a)))
    return cq.Workplane("XY").polyline(pts).close().extrude(width).faces(">Z").workplane().hole(bore)


def column_clamp():
    """Split collar that carries the driven gear on the steering column. Two M6 bolts close the split."""
    rp = MODULE * GEAR_TEETH / 2
    g = gear(GEAR_TEETH, MODULE, GEAR_W, COLUMN_D)
    hub = (cq.Workplane("XY").workplane(offset=GEAR_W).circle(COLUMN_D / 2 + 9).circle(COLUMN_D / 2).extrude(18))
    body = g.union(hub)
    split = cq.Workplane("XY").center(0, -(rp + 10) / 2).rect(1.5, rp + 10).extrude(GEAR_W + 18)
    body = body.cut(split)
    for z in (GEAR_W + 5, GEAR_W + 13):
        bolt = cq.Workplane("YZ").workplane(offset=-20).center(-(COLUMN_D / 2 + 4.5), z).circle(CLAMP_BOLT / 2).extrude(40)
        body = body.cut(bolt)
    return body


def pinion():
    return gear(PINION_TEETH, MODULE, GEAR_W, 6.0)  # MEASURE: motor shaft (6 mm D-shaft assumed)


def motor_bracket():
    """Plate from the dash support to the motor: slotted so the pinion mesh can be set."""
    centre = MODULE * (GEAR_TEETH + PINION_TEETH) / 2
    p = cq.Workplane("XY").rect(centre + 70, 60).extrude(PLATE_T)
    p = p.cut(cq.Workplane("XY").center(centre / 2, 0).slot2D(MOTOR_BOSS + 10, MOTOR_BOSS + 2, 0).extrude(PLATE_T))
    for a in (45, 135, 225, 315):
        x = centre / 2 + MOTOR_FLANGE_BC / 2 * math.cos(math.radians(a))
        y = MOTOR_FLANGE_BC / 2 * math.sin(math.radians(a))
        p = p.cut(cq.Workplane("XY").center(x, y).slot2D(8, 3.4, 0).extrude(PLATE_T))
    # Column end: half-clamp around the column housing, two M6 slots for the dash support.
    for y in (18, -18):
        p = p.cut(cq.Workplane("XY").center(-centre / 2 - 20, y).slot2D(14, CLAMP_BOLT, 0).extrude(PLATE_T))
    return p


def pedal_bracket():
    """Frame bracket for the pedal actuator with the neutral stop.

    The actuator's rear clevis pins here; its rod reaches the toe side of the rocker pedal through
    the latch. The stop tab sits where the rod end is at full retraction with the pedal in neutral,
    so nothing can pull the pedal onto the heel (reverse) side. A slotted M8 hole lets the stop be
    set to neutral at installation."""
    base = cq.Workplane("XY").rect(120, 50).extrude(PLATE_T)
    base = base.faces(">Z").workplane().pushPoints([(-45, 0), (45, 0)]).slot2D(18, 8.4, 0).cutThruAll()
    ear = cq.Workplane("XZ").workplane(offset=-15).center(-30, PLATE_T + 20).rect(20, 40).extrude(5)
    ear2 = cq.Workplane("XZ").workplane(offset=10).center(-30, PLATE_T + 20).rect(20, 40).extrude(5)
    pin = cq.Workplane("XZ").workplane(offset=-20).center(-30, PLATE_T + 30).circle(3.2).extrude(40)
    stop = (cq.Workplane("XY").workplane(offset=PLATE_T).center(40, 0).rect(10, 40).extrude(35)
            .faces(">X").workplane().center(0, 0).slot2D(16, 8.4, 90).cutThruAll())
    return base.union(ear).union(ear2).union(stop).cut(pin)


def antenna_mount():
    """End cap for the antenna bar: slides over the 1 in tube, 5/8-11 UNC stud boss for a survey antenna."""
    m = cq.Workplane("XY").rect(TUBE + 6, TUBE + 6).extrude(40).faces(">Z").workplane().rect(TUBE + 0.4, TUBE + 0.4).cutBlind(-32)
    m = m.faces("<Z").workplane().circle(14).extrude(12).faces("<Z").workplane().hole(15.9 * 0.85)  # tap 5/8-11 UNC
    m = m.faces(">X").workplane().hole(5.5)  # M5 cross bolt through the tube
    return m


def bar_clamp():
    """Centre clamp: holds the antenna bar on the rear mast bracket, two U-bolt holes."""
    c = cq.Workplane("XY").rect(80, 50).extrude(PLATE_T).faces(">Z").workplane().pushPoints(
        [(-TUBE / 2 - 5, 15), (TUBE / 2 + 5, 15), (-TUBE / 2 - 5, -15), (TUBE / 2 + 5, -15)]).hole(6.5)
    return c


def radar_mount():
    """Front radar bracket: 10 degrees down-tilt so the 60 GHz beam meets the grass about 4 m ahead."""
    plate = cq.Workplane("XY").rect(60, 40).extrude(PLATE_T).faces(">Z").workplane().pushPoints([(-20, 0), (20, 0)]).hole(6.5)
    face = (cq.Workplane("XZ").workplane(offset=-20).center(0, PLATE_T + 25).rect(60, 50).extrude(PLATE_T)
            .rotate((0, 0, PLATE_T), (1, 0, PLATE_T), 10))
    face = face.faces("<Y").workplane().pushPoints([(-17.5, 0), (17.5, 0)]).hole(3.4)
    return plate.union(face)


PARTS = {"column_clamp": column_clamp, "pinion": pinion, "motor_bracket": motor_bracket, "pedal_bracket": pedal_bracket,
         "antenna_mount": antenna_mount, "bar_clamp": bar_clamp, "radar_mount": radar_mount}

if __name__ == "__main__":
    for name, fn in PARTS.items():
        s = fn()
        cq.exporters.export(s, str(OUT / f"{name}.step"))
        cq.exporters.export(s, str(OUT / f"{name}.stl"), tolerance=0.05, angularTolerance=0.2)
        cq.exporters.export(s, str(OUT / f"{name}.svg"), opt={"width": 440, "height": 320, "marginLeft": 30, "marginTop": 30, "showHidden": False,
                                                               "projectionDir": (-1, -1.4, 1.1), "strokeColor": (12, 15, 19)})
        bb = s.val().BoundingBox()
        print(f"{name:<15} {bb.xlen:6.1f} x {bb.ylen:6.1f} x {bb.zlen:6.1f} mm, volume {s.val().Volume() / 1000:6.1f} cm3")
