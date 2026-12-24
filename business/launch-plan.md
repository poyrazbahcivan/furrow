# Launch plan

Status: plan. Nothing is posted until Poyraz approves each post. Week 0 is the first public post,
which follows the first field run on the D170: every channel leads with real footage and numbers,
with simulation clearly labelled as simulation.

## Calendar

| Week | Channel (plan section 4) | What goes out |
|---|---|---|
| -4 | 9. GitHub | Repository public, README, release v0.1.0, social preview |
| -4 | 10. GitHub Sponsors | Sponsor button, one tier, no rewards that cost hardware |
| -3 | 1. Hackaday.io | Project page and log 1: why a retrofit, the safety split |
| -2 | 1. Hackaday.io | Log 2: model-checking the supervisor |
| -2 | 14. CMU | Project Olympus and Swartz Center office hours; Robotics Club demo |
| -1 | 13. RTK vendors | Featured-project request to vendors whose modules the kit uses |
| 0 | 4. Show HN | Browser simulator as the hook |
| 0 | 3. Reddit | r/embedded, r/robotics (one per day, each sub's rules read first) |
| 1 | 5. YouTube | Build video 1: first field run, plus a 60 s short |
| 1 | 6. Reels / TikTok | Field footage only |
| 1 | 12. AgOpenGPS forum | Technical post on the vehicle profile format |
| 2 | 3. Reddit | r/lawncare, r/homestead, r/esp32 |
| 2 | 18. Press kit | The Robot Report, Hackster.io, Electrek: photos, numbers, contact form |
| 3 | 16. SEO | "Autonomous riding mower conversion" and the D170 install guide as pages |
| 3 | 17. Updates | Monthly build update as a site page and RSS, no email collection |
| 4 | 11. Landscapers | Discovery interviews with 10 crew owners (`discovery/`) |
| 4 | 19. Workshops | One makerspace demo in Pittsburgh |
| 6 | 20. Referrals | Credit for compatibility reports on new models |
| 6 | 15. Grants | Applications from `grants.md` as calls open |
| 8 | 8. Tindie | Bare boards (`tindie.md`) once 10 are built and bench-tested |
| 10 | 7. Crowd Supply | Campaign application (`crowd-supply.md`) |
| varies | 2. Hackaday Prize | Enter if the year's theme fits |

## Copy drafts

**Show HN.** Show HN: Furrow, an open retrofit that makes a riding mower mow by itself (browser sim)

> I'm an ECE student rebuilding the self-driving kit I first built for my John Deere D170.
> The planner, filter and controller are one C++ core that runs on an ESP32-S3 and, compiled to
> WebAssembly, in the page linked here: draw a lawn and watch it plan and mow. A separate STM32
> safety processor holds the e-stops, bumper and remote link and can cut drive power in hardware;
> its C code is model-checked (39,134 states, 0 violations). Field results from the D170 are in
> the repo next to the simulation results, labelled as such. Happy to answer anything.

**Hackaday.io log 1.** Why retrofit instead of a robot mower

> Robot mowers are small and slow; a lawn tractor already cuts 42 inches at walking pace. Furrow
> adds a column motor, a pedal actuator that can only press the forward side (a mechanical stop
> blocks reverse), dual-antenna RTK and a safety processor that the navigation computer cannot
> override. This log covers the split between the two processors and why the safety one runs no
> Wi-Fi at all.

**Reddit (r/embedded).** Model-checking the safety MCU of a self-driving lawn tractor

> The supervisor is a 1 kHz state machine in C. The test suite enumerates every reachable state
> under every input combination: 39,134 states, 31 million transitions, 13 requirements, no
> violations. Repo and write-up linked. Interested in how others verify small safety MCUs.

**Short video caption.** Old lawn tractor, new brain. Real footage, first autonomous pass.
(Use only with field footage.)
