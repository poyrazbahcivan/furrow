# Install service

Status: offer draft for the Pittsburgh area. Price is a proposal.

## Offer

Furrow installs the full kit on your lawn tractor, calibrates it, maps your yard with you and
walks you through the remote and the e-stops. About 4 hours on site.

| | |
|---|---|
| Price | $299 (proposal), kit bought separately |
| Supported | John Deere D170; other models after a compatibility check |
| You provide | The mower, a level spot, a 120 V outlet, the yard boundary walk |

## Checklist (follows `docs/install-guide.md`)

1. Battery disconnected; mower on level ground, parking brake on.
2. Steering: column clamp and gear fitted, mesh set with the motor bracket slots (production kits: cross pin fitted).
3. Pedal: actuator bracket bolted, neutral stop set so full retraction holds the pedal at neutral.
   Check: actuator fully retracted, engine running, wheels do not turn.
4. Antenna bar on the rear mast, baseline 1.00 m, cables strain-relieved.
5. Radar on the front bracket, 10 degree down-tilt. Bumper switch fitted and tested.
6. Harness routed clear of the deck, belts and exhaust. Seat and PTO relays wired per the profile.
7. Calibration from the ops console (Calibrate): steering full left, straight, full right; pedal heel, neutral, toe.
8. Pair the remote (`tools/pair.py`); confirm e-stop, link loss and bumper each stop the mower.
9. Draw the lawn and no-go zones in the console, send the mission; run one supervised mow with the owner holding the remote.
10. Hand over: remote use, e-stop, charging, what to do on a fault code.
