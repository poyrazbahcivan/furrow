# Product

<!-- impeccable:product-schema 1 -->

Facts below come from Poyraz's brief (2026-12-24), the v0 project (Resurrected Rover, 2024) and this
repository. Poyraz delegated product and design decisions ("you know best, you decide"); lines marked
*(inferred)* are Kalman's calls from that brief and stay open to his correction.

## Platform

web

## Stack

delegated: static HTML, CSS and vanilla JavaScript modules, no framework. The site and the ops
console both load the real C++ core as WebAssembly (`sim/wasm`), so a build step beyond copying
files and the `.wasm` adds nothing. The ops console is an installable PWA, which covers the
"app on the Mac" request without a native shell.

## Users

1. **Recruiters, professors and engineers** evaluating Poyraz (CMU ECE freshman) through this
   project. They give a page under a minute and judge on evidence: real circuits, real code,
   measured or simulated numbers with method stated.
2. **Builders who own a riding mower or compact tractor** (makers, homeowners with 0.5 to 3 acres,
   the OpenMower crowd one size up) who want a kit, a board, or the open design files.
   *(inferred)*
3. **Landscaping operators and OEMs** looking at supervised autonomy for existing fleets: pilot
   or licensing conversations. *(inferred)*
4. **The operator at the machine** (Poyraz first): plans the lawn, watches the run, stops it,
   reads why it paused. Uses the ops console on a laptop or phone in the yard.

## Product Purpose

Furrow turns a riding mower the owner already has (first target: John Deere D170, a 2019 lawn
tractor) into a supervised autonomous mower. The kit drives, steers and cuts along a planned
coverage path; the operator starts the engine, arms the kit with a handheld remote and stays in
line of sight. Success: the lawn mowed in stripes with no missed strips, and every stop happens
for a stated reason within a bounded distance.

## Positioning

An open, safety-first retrofit kit: an independent safety supervisor with a dual-channel stop
chain that no network message can arm, RTK positioning, and every number published with the
code and method that produced it. Commercial autonomy (Deere, Greenzie, Scythe) is closed and
fleet-priced; consumer robot mowers (Mammotion) are small dedicated machines; OpenMower upgrades
small robot mowers only. Furrow is the open retrofit for the machine people already own.

## Operating Context

- Backyards and small properties with trees, beds, sheds and canopy that degrades RTK.
- Operator stands in the yard with the remote; the ops console runs on a laptop or phone over
  the kit's own Wi-Fi access point (no internet needed in the field).
- Evaluators read on desktop and phone, often from a resume link or GitHub.

## Capabilities and Constraints

- Built and verified in this repo: core library (EKF, pure pursuit and Stanley, coverage planner
  with curvature-bounded turns, world-frame radar tracks, detours, probabilistic geofence),
  simulator with Monte Carlo, safety MCU firmware, remote firmware, ESP32-S3 application
  firmware, circuit netlists with ERC, WebAssembly build of the core.
- Not yet built or measured: physical boards, field runs on the D170. Every hardware number is a
  design value or a simulation result and must be labelled so.
- No payments, accounts or customer data collection until Poyraz approves it. A waitlist may
  only be a mailto or a static form with no backend until then.
- Terminology: "arm", "protective stop", "dead-man", "pass", "headland", "coverage", "fix/float".

## Brand Commitments

- Name: **Furrow**. Origin story: Resurrected Rover (v0, 2024) rebuilt from first principles.
- Not affiliated with John Deere. Never use Deere green-and-yellow, the leaping deer, or anything
  that reads as Deere branding. "Tested on a John Deere D170" is a factual compatibility statement.
- Voice: plain, exact, engineering-first. States limits openly ("designed toward ISO 13849
  Category 3, not certified").

## Evidence on Hand

- Simulation: `results/mc_pp_summary.json`, `results/mc_stanley_summary.json` (200 runs each),
  backyard scenario plots via `tools/plot_run.py`.
- Hardware: `hardware/main-board/`, `hardware/remote/` netlists and BOMs; `hardware/README.md`
  calculations.
- Code: all of `core/`, `firmware/`, `sim/`; CI workflow.
- v0 audit: `docs/PLAN.md` section 1 (16 issues).
- Absent, do not fabricate: photos of the built kit, field footage, customers, testimonials,
  press, prices paid, user counts.

## Product Principles

1. Safety is a separate machine: the stop path never depends on the software that drives.
2. Evidence over adjectives: every claim links to the code, the test or the run behind it.
3. Retrofit, not replace: works with the owner's machine and keeps manual driving intact.
4. Open by default: designs, code and data are inspectable and reproducible.

## Accessibility & Inclusion

WCAG 2.2 AA for both site and console. The console is used outdoors in sunlight and gloves:
large targets, high contrast in both themes, state never shown by colour alone. *(inferred)*
