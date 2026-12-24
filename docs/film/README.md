# Demo film

`furrow-console-dark.webm` and `furrow-console-light.webm` (1280x720, about 32 s; release assets,
not in git) are recorded from the ops console running the real Furrow core in the browser at 40x:

1. Two obstacles placed on the lawn, mission started.
2. Mowing in straight passes; the plan ahead in cyan; obstacles found ahead and passed.
3. Remote e-stop pressed: "Stopped", with the cause in words.
4. Reset and arm: mowing resumes where it stopped.

Rebuild: serve `site/` and run `PW_NO_SANDBOX=1 node docs/film/record.mjs http://127.0.0.1:8794`.
This is simulation footage and is labelled as such wherever it is used.

## Shot list for real footage (first field day)

| # | Shot | Length | Notes |
|---|---|---|---|
| 1 | Wide, static: the D170 in the yard, kit fitted, operator holding the remote | 5 s | Establishes "the mower you already own" |
| 2 | Close: column motor turning the wheel with nobody on the seat | 4 s | Low angle, wheel and gear ring in frame |
| 3 | Close: pedal actuator and latch, pedal moving forward | 4 s | Show the neutral stop |
| 4 | Drone or high wide: first straight passes, stripes forming | 10 s | Same lawn as the simulation if possible |
| 5 | Phone screen: ops console live, state word "Mowing" | 4 s | Screen recording, not filmed |
| 6 | E-stop: operator presses, machine stops; tape on the grass for the distance | 8 s | Slow motion from the side; publish the measured distance |
| 7 | Split screen: simulator path vs real track over the same lawn | 8 s | Overlay from logged RTK positions |
| 8 | End card: repository link, "simulated and field-tested results in the repo" | 3 s | No music claims, no slogans |

Rules: real footage only for real claims, no staged stops, every number on screen comes from
`results/`. Nobody within 10 m of the machine while it moves.
