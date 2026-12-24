// Packet window: the real Furrow core (WebAssembly) planning and mowing the backyard scenario.
import { loadFurrow, STATE, MODES, EVENTS } from "../sim/furrow.mjs";
import { LawnPainter, palette, onThemeChange, drawGrid, drawScale, drawScene, drawDrops, drawPlanAhead, drawMower } from "./lawn.mjs";

const canvas = document.getElementById("field");
const win = document.getElementById("window");
const ctx = canvas.getContext("2d");
const el = (id) => document.getElementById(id);
const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;

let pal = palette();
onThemeChange(() => { pal = palette(); });
const SPEEDS = [10, 40, 120];

let sim, scenario, plan, pathS, painter, view;
let running = false, speedIdx = 1, stopped = false, last = 0, drops = [];


function fit() {
  const r = canvas.getBoundingClientRect();
  const dpr = Math.min(devicePixelRatio || 1, 2);
  canvas.width = Math.round(r.width * dpr);
  canvas.height = Math.round(r.height * dpr);
  if (!plan) return;
  // Fit the lawn (with a small margin) into the window, y up.
  const xs = scenario.lawn.outer.map((p) => p[0]), ys = scenario.lawn.outer.map((p) => p[1]);
  const minX = Math.min(...xs) - 2, maxX = Math.max(...xs) + 2, minY = Math.min(...ys) - 2, maxY = Math.max(...ys) + 2;
  const k = Math.min(canvas.width / (maxX - minX), canvas.height / (maxY - minY));
  const ox = (canvas.width - k * (maxX - minX)) / 2 - k * minX;
  const oy = (canvas.height + k * (maxY - minY)) / 2 + k * minY;
  view = { k, ox, oy, dpr };
}
const X = (x) => view.ox + view.k * x;
const Y = (y) => view.oy - view.k * y;

function ring(pts) {
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y))));
  ctx.closePath();
}

function draw() {
  if (!view) return;
  const s = sim.state();
  ctx.fillStyle = pal.mapBg;
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  drawGrid(ctx, view, canvas.width, canvas.height, pal);
  ring(scenario.lawn.outer);
  ctx.fillStyle = pal.lawn;
  ctx.fill();
  painter.paint(ctx, X, Y, view.k, sim.raster(), s[STATE.progress], s[STATE.sweepAngle], () => ring(scenario.lawn.outer), pal);
  drawScene(ctx, X, Y, view, scenario, pal, ring);
  drawDrops(ctx, X, Y, view, drops, pal);
  if (!s[STATE.done]) drawPlanAhead(ctx, X, Y, view, plan.path, pathS, s[STATE.progress], 32, pal);
  drawMower(ctx, X, Y, view, s[STATE.x], s[STATE.y], s[STATE.heading], pal);
  drawScale(ctx, view, canvas.width, canvas.height, pal);

  // Telemetry
  const mode = MODES[s[STATE.mode]] ?? "Idle";
  const word = stopped ? "Stopped" : s[STATE.done] ? "Done" : s[STATE.pause] ? "Paused" : mode === "Auto" ? "Mowing" : mode;
  el("r-mode").textContent = word;
  el("r-status").dataset.tone = stopped ? "stop" : word === "Mowing" || word === "Done" ? "ok" : word === "Paused" || word === "Aligning" ? "warn" : "idle";
  el("r-cov").textContent = `${(s[STATE.coverage] * 100).toFixed(1)}%`;
  const t = Math.floor(s[STATE.t]);
  el("r-time").textContent = `${Math.floor(t / 60)}:${String(t % 60).padStart(2, "0")}`;
  el("r-fix").textContent = s[STATE.posSigma] < 0.05 ? "RTK fixed" : "RTK float";
  el("r-sigma").textContent = `${(s[STATE.posSigma] * 100).toFixed(1)} cm`;
  el("r-xte").textContent = `${(Math.abs(s[STATE.xte]) * 100).toFixed(1)} cm`;
  el("r-speed").textContent = `${Math.abs(s[STATE.speedCmd]).toFixed(2)} m/s`;
}

function frame(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (running && sim) {
    const more = sim.advance(dt * SPEEDS[speedIdx]);
    if (!more) setRunning(false);
  }
  draw();
  requestAnimationFrame(frame);
}

function setRunning(on) {
  running = on;
  el("b-run").setAttribute("aria-pressed", String(on));
  el("b-run").textContent = on ? "Pause" : "Mow";
}

function reset() {
  plan = sim.create(scenario);
  pathS = new Float32Array(plan.path.length / 3);
  for (let j = 1; j < pathS.length; j++) {
    pathS[j] = pathS[j - 1] + Math.hypot(plan.path[3 * j] - plan.path[3 * j - 3], plan.path[3 * j + 1] - plan.path[3 * j - 2]);
  }
  painter = new LawnPainter(plan);
  drops = [];
  setStopped(false);
  fit();
}

function setStopped(on, why = "E-stop pressed") {
  stopped = on;
  el("stamp-why").textContent = why;
  if (on) win.setAttribute("data-stopped", ""); else win.removeAttribute("data-stopped");
  el("b-stop").textContent = on ? "Release and re-arm" : "E-stop";
}

async function main() {
  [sim, scenario] = await Promise.all([
    loadFurrow(new URL("../sim/furrow.wasm", import.meta.url)),
    fetch(new URL("../sim/backyard.json", import.meta.url)).then((r) => r.json()),
  ]);
  el("seed").textContent = scenario.seed;
  reset();
  new ResizeObserver(fit).observe(canvas);

  el("b-run").onclick = () => setRunning(!running);
  el("b-speed").onclick = () => {
    speedIdx = (speedIdx + 1) % SPEEDS.length;
    el("b-speed").textContent = `Speed ${SPEEDS[speedIdx]}x`;
  };
  el("b-replay").onclick = () => { reset(); setRunning(true); };
  el("b-stop").onclick = async () => {
    if (!stopped) {
      sim.event(EVENTS.estop);
      setStopped(true);
      return;
    }
    // Release the mushroom, press reset once to clear the latched stop, once more to arm.
    sim.event(EVENTS.estopRelease);
    sim.advance(0.2); sim.event(EVENTS.ack);
    sim.advance(0.3); sim.event(EVENTS.ack);
    sim.advance(0.3); sim.event(EVENTS.resume);
    setStopped(false);
    setRunning(true);
  };
  canvas.addEventListener("click", (e) => {
    const r = canvas.getBoundingClientRect();
    const px = (e.clientX - r.left) * view.dpr, py = (e.clientY - r.top) * view.dpr;
    const x = (px - view.ox) / view.k, y = (view.oy - py) / view.k;
    sim.addObstacle(x, y, 0.3);
    drops.push([x, y]);
    if (!running && !stopped) setRunning(true);
  });

  // Start mowing when the simulator is on screen, unless the visitor prefers less motion.
  if (!reduceMotion) {
    new IntersectionObserver((entries, obs) => {
      if (entries[0].isIntersecting) { setRunning(true); obs.disconnect(); }
    }, { threshold: 0.4 }).observe(canvas);
  }
  last = performance.now();
  requestAnimationFrame(frame);
}

main().catch((err) => {
  el("r-mode").textContent = "Simulator unavailable";
  console.error(err);
});

// Theme: follows the device until the visitor picks one.
const themeBtn = el("theme");
const order = ["system", "light", "dark"];
let theme = document.documentElement.dataset.theme || "system";
themeBtn.textContent = `Theme: ${theme}`;
themeBtn.onclick = () => {
  theme = order[(order.indexOf(theme) + 1) % order.length];
  if (theme === "system") { delete document.documentElement.dataset.theme; try { localStorage.removeItem("furrow-theme"); } catch {} }
  else { document.documentElement.dataset.theme = theme; try { localStorage.setItem("furrow-theme", theme); } catch {} }
  themeBtn.textContent = `Theme: ${theme}`;
};
