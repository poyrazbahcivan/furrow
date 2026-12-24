# Installation guide: John Deere D170

**Status: procedure for the design. Not yet performed on a machine.** Steps marked
**Measure** produce numbers that go into `profiles/john-deere-d170.json`.

Time: about 4 hours for a first install. Two people for the antenna bar.

## Safety first

- Park on level ground, blades disengaged, parking brake on, key out.
- Disconnect the battery negative before touching any wiring.
- Never test the kit with anyone within 10 m of the machine. Keep the remote's e-stop in hand.

## Tools and parts

Metric and SAE socket sets, torque wrench (5 to 50 N m), multimeter, wire strippers and crimper
for Molex Mega-Fit, 10 mm drill bit, zip ties. Kit: main controller, column motor with clamp,
pedal actuator with latch and bracket, antenna bar with two GNSS antennas, radar and bumper bar,
harness, remote.

## 1. Before you start: inspect the machine

1. **Pedal return spring.** With the engine off, rock the pedal fully forward and release, then fully back and release. It
   must snap back to neutral with no hesitation. Look for a stretched, rusted or unhooked spring.
   If it does not return crisply, stop here and replace the spring: the kit's stop depends on it.
2. **Seat switch.** Engine running, blades engaged, lift off the seat: the engine must stop.
3. **Brakes and tyres.** Normal service condition, tyre pressures to the manual.
4. **Measure:** steering wheel turns lock to lock; road-wheel angle at full lock.

## 2. Main controller

1. Mount the enclosure under the seat pan on the rear of the frame, connectors facing down.
2. Route the power lead to the battery with the 30 A ATO fuse within 150 mm of the positive terminal.
3. Keep motor leads and antenna cables apart from the ignition coil.

## 3. Steering column motor

1. Remove the steering wheel cap. Fit the gear ring to the column below the wheel.
2. Clamp the motor bracket to the dash support so the pinion meshes with the ring, backlash
   just perceptible. Torque the clamp bolts to the value on the bracket drawing.
3. Turn the wheel lock to lock by hand: it must turn freely with the motor unpowered.
4. **Measure:** peak torque at the wheel nut, standstill on grass, with a torque wrench.

## 4. Pedal actuator and latch

1. Bolt the actuator bracket to the frame below the right footrest.
2. The D170 has one rocker pedal (toe forward, heel reverse). Connect the actuator through the
   latch to the toe side only, and set the bracket's neutral stop so the actuator's fully
   retracted end holds the pedal exactly at neutral.
3. Check the stop: drive the actuator fully retracted (bench power, wheels off the ground). The
   pedal must sit at neutral and the wheels must not turn. It must never reach the heel side.
4. With the latch unpowered, the pedal must move freely and return to neutral on its own.
5. **Measure:** time from latch release at full pedal to neutral (phone slow-motion video, 240 fps).

## 5. Antennas, radar and bumper

1. Fit the antenna bar on the rear bracket, antennas 1.0 m apart, clear view of the sky.
2. Mount the radar on the front, centred, level, at the height on the bracket drawing.
3. Fit the bumper bar ahead of the front axle so it actuates before the deck contacts anything.
4. **Measure:** bumper and widest-point offsets from the rear axle centre.

## 6. Harness and power-up

1. Connect the harness at the controller: power, motors, safety I/O (e-stop A and B, bumper),
   machine interface (latch, PTO, seat), sensors.
2. Reconnect the battery. Both status LEDs light; the safety LED blinks while it self-tests.
3. Pair the remote (`tools/pair.py`) and check the console shows "Safe, not armed".
4. Calibrate (console, Mower, Calibrate), engine off: steering full left, straight and full right;
   pedal heel down, neutral and toe down, each moved by hand. The heel point lets the kit detect
   the pedal past neutral; it never drives in reverse.

## 7. Commissioning checks (every one must pass)

1. **E-stop test, before every session.** Arm, request a slow start in an open area, press the
   remote's e-stop: drive and blades stop and the console shows the cause. Repeat with the
   machine-mounted e-stop.
2. **Link loss.** Switch the remote off while moving slowly: the machine stops within 300 ms of
   the last frame.
3. **Bumper.** Press the bumper by hand while moving slowly: the machine stops.
4. **Welded switch test.** The supervisor's arm sequence reports "switch test passed".
5. **Measure:** stop distance from 1.5 m/s on dry grass, 20 trials, tape measure. Publish the
   95th percentile in the profile and `results/`.

## Before every mowing session

- E-stop test (7.1).
- Walk the lawn for toys, hoses and animals; mark new obstacles in the console.
- Pedal spring returns crisply.
