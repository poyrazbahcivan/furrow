# 0006. Pure pursuit as the shipped tracker

**Context.** Two standard geometric trackers fit a slow Ackermann vehicle: pure pursuit and Stanley. Both were implemented and run on the same 200 Monte Carlo seeds.

**Decision.** Ship pure pursuit with speed-scheduled lookahead.

**Evidence.** Pure pursuit: 200 of 200 runs completed, 6.6 cm path RMS, 97.46% cut, 19 min 12 s. Stanley: 198 of 200, 19.5 cm, 95.98%, 24 min 22 s. Stanley's front-axle reference reacts to steering backlash and the column motor's rate limit.

**Status.** Accepted. Stanley stays in the code as a baseline (`--stanley`).
