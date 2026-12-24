# Mechanical CAD

Parametric parts in CadQuery (`furrow_cad.py`). One command writes STEP for machining, STL for
printed prototypes and SVG drawings to `cad/out/`:

```sh
.venv/bin/pip install cadquery
.venv/bin/python cad/furrow_cad.py
```

| Part | Size (mm) | Material | Purpose |
|---|---|---|---|
| `column_clamp` | 93 x 93 x 28 | 6061-T6, or PETG/CF for fit checks | Split collar on the steering column carrying the 60-tooth driven gear |
| `pinion` | 25 x 25 x 10 | Steel (machined) | 15-tooth pinion on the motor shaft, module 1.5 |
| `motor_bracket` | 126 x 60 x 5 | 6061-T6 plate | Holds the motor; slots set the gear mesh |
| `pedal_bracket` | 120 x 50 x 45 | 6061-T6 | Actuator clevis and the adjustable neutral stop (ADR 0004) |
| `antenna_mount` | 31 x 31 x 52 | 6061-T6 or PETG | Tube end cap with a 5/8-11 UNC boss for a survey antenna |
| `bar_clamp` | 80 x 50 x 5 | 6061-T6 plate | Holds the 1 m antenna bar on the rear mast bracket (U-bolts) |
| `radar_mount` | 60 x 40 x 58 | 6061-T6 | 10 degree down-tilt for the radar |

Parameters at the top of the script marked MEASURE are D170 design targets: column diameter,
motor flange and shaft, actuator pin-to-pin length. Measure the machine, change them, re-export.
The gear teeth are simplified for printed prototypes; machine the real gear with an involute
cutter for the same module and tooth count.

## Hand checks

Inputs marked *target* are not yet measured (see `profiles/john-deere-d170.json`).

**Steering drive.** Target peak torque at the column 15 N m at standstill on grass, 5 N m
rolling (*target*). With 2.5 turns lock to lock (*target*) in 1.5 s, the column turns at 100 rpm;
through the 4:1 gear pair (efficiency 0.9) the motor needs about 400 rpm and 4.2 N m at
standstill, and about 58 W while rolling. A 12 V gearmotor in the 100 to 150 W class fits; each
BTN8982 half-bridge on the main board handles the current.

**Column clamp slip.** Two M6 8.8 bolts at a conservative 5 kN preload each, friction 0.15 on a
19.05 mm column: slip torque about 28.6 N m, a factor of 1.9 over the 15 N m target. That is
adequate for prototypes but not for a product: production units add a cross pin through the
collar and column, so torque never relies on friction alone.

**Pedal bracket ears.** Actuator force 200 N on a 30 mm lever, shared by two 20 x 5 mm ears:
bending stress about 36 MPa against 276 MPa yield for 6061-T6, a factor of 7.7.

**Neutral stop.** The stop is set at installation so the actuator's fully retracted end holds
the pedal exactly at neutral; the install guide checks the wheels do not turn with the actuator
fully retracted. The stop takes the actuator's full 200 N if it is driven against it.
