# Fault tree: machine does not stop on demand

Top event: the operator demands a stop (machine e-stop, remote e-stop or letting go of the
remote), and the machine is still driving 2 s later.

```
                         TOP: machine still driving 2 s after a stop demand
                                              |
                                             OR
              ________________________________|_______________________________
             |                                |                               |
   G1: VACT stays energised        G2: VACT drops but motion       G3: demand never reaches
                                       continues                       the safety domain
             |                                |                               |
            AND                              AND                              OR
      _______|_______                  _______|________               ________|_________
     |               |                |                |             |                  |
 G1a: switch A    G1b: switch B   B6: pedal does   B7: engine     B8: remote stop     (machine e-stop
 stays on         stays on        not return to    keeps running  frame lost AND      is wired, so it
     |               |            neutral (latch   (seat relay    link-loss stop      can only fail
    OR              OR            stuck, spring    welded, or     disabled: not       through G1)
   _|___          __|____         broken)          OEM interlock  possible in
  |     |        |       |                         defeated)      firmware, S3
 B1    B2       B3       B4                                       (model-checked)
 A     MCU      B        gate output stuck
 welded holds A welded   high AND MCU holds B
 (weld  on (stuck/       (weld test before   (B4 needs two faults:
 test)  hung)            every arm)          gate and MCU)
```

## Minimal cut sets

| Cut set | Order | Mitigation |
|---|---|---|
| {B1, B3}: both switches welded | 2 | Weld test before every arm and VMID/VACT feedback: a first weld latches FAULT, so the second must occur within one session |
| {B1, B4}: switch A welded, and gate stuck high with the MCU holding B | 3 | Same feedback checks |
| {B2, B3}: MCU holds A, and switch B welded | 2 | Watchdog on the MCU, weld test on B, hardware gate opens B on a machine e-stop |
| {B6, B7}: pedal stuck, and engine kill lost | 2 | Two diverse mechanical paths; actions in the FMEA (items 12, 13, 14) |
| {B8} | n/a | Not possible by design: link loss is itself a stop cause |

No single-point failure remains in the electrical stop chain. The order-2 sets need two
independent faults in one session, because the first fault is detected (FMEA items 1, 3, 5, 6,
and 9). Before the hardware gate was added, a single MCU fault (holding both A and B) was a
first-order cut set. That is why the gate exists.

The mechanical order-2 set {B6, B7} has the weakest detection: the seat relay has no mirror
contact (FMEA item 14). That is the top item for the next hardware revision.
