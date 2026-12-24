# Grant and competition drafts

Status: drafts filled with project facts. Check each programme's current call, eligibility and
deadline before applying; none is assumed open. Poyraz submits.

## Shared facts block

- **Project.** Furrow, an open retrofit kit that makes an existing lawn tractor mow on its own,
  with a separate safety processor. First machine: John Deere D170.
- **Team.** Poyraz Bahcivan, Carnegie Mellon ECE, first year. Hardware, firmware, software.
- **Built.** Three circuit designs as code (main board, remote, base station), firmware for three
  processors, a C++ navigation core shared by the firmware and a browser simulator, an ops
  console, a hardware-in-the-loop bench, mechanical CAD, safety case.
- **Evidence (simulation).** 200 Monte Carlo runs: 97.46% of the lawn cut, 6.6 cm RMS path
  tracking, 0 collisions. Stops from 1.5 m/s: e-stop 0.56 m mean. Safety code model-checked:
  39,134 states, 0 violations.
- **Next.** Field validation on the D170, then 10 kits for pilot users.
- **Ask.** Parts for two more test machines and a field season (amount per programme).

## CMU entrepreneurship competition (draft answers)

**Problem.** Riding-mower owners spend hours a week on straight-line mowing. Robot mowers are
small, slow and replace a machine people already own.

**Solution.** A kit that automates the mower they have, with safety that does not depend on the
navigation software.

**Why now.** Dual-antenna RTK modules are now under $200 at distributors (UM982 listing,
2026-12-24), which makes centimetre heading affordable in a kit.

**Business model.** Kit sales (proposed $1,999 full kit, $899 electronics, $449 base station),
install service, B2B per-acre pilots. Unit economics: 48% gross margin at 1000 units on current
quotes (`unit-economics.md`).

**Validation to date.** Simulation and model checking only; customer discovery starts with the
interview kit in `discovery/`. No customers yet.

## NSF I-Corps (team application, draft)

**Hypothesis to test.** Owners of riding mowers on half an acre or more, and small landscaping
crews, will pay for automation of machines they already own if safety is demonstrable.

**Discovery plan.** 100 interviews across four segments (homeowners, crews, makers, dealers)
with the script in `discovery/interview-script.md`, logged in `tracking.csv`.

## Sustainability-themed programmes (draft angle)

Stated carefully, without claims the project has not measured:

- **Reuse.** The kit extends the working life of a machine the owner already has, instead of
  selling a second machine.
- **Efficiency.** Planned passes reduce engine run time per cut compared with the project's own
  baseline tracker (19.2 vs 24.4 minutes in simulation). There is no measured comparison with a
  human driver yet; the field season adds one.
- **Electric path.** The kit drives the steering and pedal electrically and is independent of
  the engine, so the same design can move to electric tractors.
