// Node check: the WASM build must reproduce the native simulator's result on the same scenario.
import { readFileSync } from "node:fs";
import { loadFurrow, STATE } from "./furrow.mjs";
const [wasmPath, scenarioPath, nativePath] = process.argv.slice(2);
const f = await loadFurrow(readFileSync(wasmPath));
const scenario = JSON.parse(readFileSync(scenarioPath, "utf8"));
const t0 = performance.now();
const plan = f.create(scenario);
while (f.advance(10)) {}
const ms = performance.now() - t0;
const m = f.metrics(), s = f.state();
const native = JSON.parse(readFileSync(nativePath, "utf8"));
console.log(`path points ${plan.path.length / 3}, raster ${plan.raster.w}x${plan.raster.h}`);
console.log(`wasm  : completed ${m.completed} time ${m.time_s.toFixed(1)} coverage ${m.coverage.toFixed(4)} collisions ${m.events.collisionSamples} live-coverage ${s[STATE.coverage].toFixed(4)} (${(ms / 1000).toFixed(1)} s wall, ${(m.time_s / (ms / 1000)).toFixed(0)}x real time)`);
console.log(`native: completed ${native.completed} time ${native.time_s.toFixed(1)} coverage ${native.coverage.toFixed(4)}`);
// The coverage plan is pure geometry and must match exactly. The closed-loop run uses sin/cos/atan2
// from wasi-libc instead of glibc; last-bit differences grow through the chaotic feedback loop, so
// the run is checked for statistical equivalence against the native 200-run Monte Carlo spread.
const planSame = Math.abs(m.plan.pathLength_m - native.plan.pathLength_m) < 1e-6 && m.plan.swaths === native.plan.swaths && m.plan.turns === native.plan.turns;
const runOk = m.completed && native.completed && m.events.collisionSamples === 0 &&
  Math.abs(m.coverage - native.coverage) < 0.005 && Math.abs(m.time_s / native.time_s - 1) < 0.02;
console.log(`plan identical: ${planSame} (path ${m.plan.pathLength_m.toFixed(3)} m vs ${native.plan.pathLength_m.toFixed(3)} m)`);
console.log(`run equivalent: ${runOk} (coverage delta ${(m.coverage - native.coverage).toFixed(4)}, time ratio ${(m.time_s / native.time_s).toFixed(4)})`);
process.exit(planSame && runOk ? 0 : 1);
