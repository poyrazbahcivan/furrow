---
version: 1
slug: "site-ops-index-html"
primary_target: "site/ops/index.html"
related_targets: []
---

# Surface: Furrow ops console (site/ops/index.html)

Mode: Operate. Inherits the site's world (packet orange, process ink, Archivo, JetBrains Mono for live values) set Restrained: orange only for the primary action and the selected source; state colours (green ok, amber paused, red stopped) always paired with words.
User: the operator in the yard (phone or laptop, often in sunlight), and evaluators trying the simulator. Task: plan the lawn, start, watch, understand every pause and stop, upload the mission. Frequency: every mowing session. Constraints: arming and e-stop are physical on the real machine; the console can request, never arm. Works offline (PWA) on the mower's own Wi-Fi.

Structure roll (surface, operate): dealt 7, 4, 5 from my list (1 map plus right inspector, 2 map plus bottom transport bar, 3 mission list plus map, 4 full map with floating corner panels, 5 timeline-first with event marks, 6 pre-arm checklist plus map, 7 phone-first status stack that widens to a rail). Lead built: 7. Kept from 5: the event log as the run's timeline. Unattended decision (owner delegated design calls).

## Direction contract
THESIS: The console answers one question first, in words: what is the machine doing and why. It refuses the dashboard default of a map wall with tiny status chips.
OWN-WORLD: Same packet world as the site, quieter: stock ground, ink rules, pill controls, one orange primary, the printed lawn illustration as the map.
STORY: The operator reads the state word and its reason, starts or pauses the mission, sees the plan ahead of the mower and the cut lawn, reads the event timeline when something stops it, and sends the mission file to the mower.
FIRST VIEWPORT: Desktop: left rail 400 px with state block, mission controls, simulated remote, live values, events; map fills the rest with a tool bar. Phone: state block, then map (4:3), then controls, remote, values, events.
FORM: Phone-first status stack, candidate 7 of 7, seed:49440b38326b923a (structure roll); world inherited from seed:0b40073180eb7bdd.
FINISH: "unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance"
