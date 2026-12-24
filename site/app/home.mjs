// Packet window: the real Furrow core (WebAssembly) planning and mowing the backyard scenario.
import { loadFurrow, STATE, MODES, EVENTS } from "../sim/furrow.mjs";

const canvas = document.getElementById("field");
const win = document.getElementById("window");
const ctx = canvas.getContext("2d");
const el = (id) => document.getElementById(id);
const reduceMotion = matchMedia("(prefers-reduced-motion: reduce)").matches;

const COLORS = {
  ground: "#e9e4d6", grass: "#4c7431", cutA: "#9ccb6c", cutB: "#7fb052", ink: "#141414",
  bed: "#8a5a3b", crown: "rgba(45, 83, 40, 0.42)", trunk: "#3b2a1c", packet: "#ff5f00", path: "#141414",
};
const SPEEDS = [10, 40, 120];

let sim, scenario, plan, pathS, shade, prevRaster, view;
let running = false, speedIdx = 1, stopped = false, last = 0, drops = [];

function hex(c) { const n = parseInt(c.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; }
const RGB = { grass: hex(COLORS.grass), a: hex(COLORS.cutA), b: hex(COLORS.cutB) };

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

function rasterCanvas() {
  const { w, h } = plan.raster;
  const off = rasterCanvas.c ??= new OffscreenCanvas(w, h);
  const octx = rasterCanvas.ctx ??= off.getContext("2d");
  const img = rasterCanvas.img ??= octx.createImageData(w, h);
  const r = sim.raster(), m = plan.raster.mask, s = sim.state();
  const sweep = s[STATE.sweepAngle];
  // Stripes: a straight pass (within 20 degrees of the sweep direction) lays the grass its way and
  // overwrites what was there, as a real deck does; turns and transits only shade grass not yet cut.
  const c = Math.cos(s[STATE.heading] - sweep);
  const side = c >= 0 ? 1 : 2;
  const straight = Math.abs(c) > 0.94;
  const d = img.data;
  for (let i = 0; i < r.length; i++) {
    if (r[i] !== prevRaster[i] && (straight || !shade[i])) shade[i] = side;
    prevRaster[i] = r[i];
    // Raster row 0 is the southern edge; the image is drawn flipped below.
    const o = i * 4;
    if (!m[i]) { d[o + 3] = 0; continue; }
    const c = shade[i] === 1 ? RGB.a : shade[i] === 2 ? RGB.b : RGB.grass;
    d[o] = c[0]; d[o + 1] = c[1]; d[o + 2] = c[2]; d[o + 3] = 255;
  }
  octx.putImageData(img, 0, 0);
  return off;
}

function ring(pts) {
  ctx.beginPath();
  pts.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y))));
  ctx.closePath();
}

function draw() {
  if (!view) return;
  const s = sim.state();
  const lw = Math.max(1.5, view.k * 0.07);
  ctx.fillStyle = COLORS.ground;
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  // Lawn, then the coverage raster (flipped so north is up).
  ring(scenario.lawn.outer);
  ctx.fillStyle = COLORS.grass;
  ctx.fill();
  const { w, h, cell, ox, oy } = plan.raster;
  ctx.save();
  ctx.imageSmoothingEnabled = false;
  ctx.translate(X(ox), Y(oy));
  ctx.scale(view.k * cell, -view.k * cell);
  ctx.drawImage(rasterCanvas(), 0, 0, w, h);
  ctx.restore();
  ring(scenario.lawn.outer);
  ctx.lineWidth = lw * 1.4;
  ctx.strokeStyle = COLORS.ink;
  ctx.stroke();

  // Flower bed (no-go) and the tree: crown printed as a translucent wash, trunk as the real obstacle.
  for (const g of scenario.noGo) {
    ring(g);
    ctx.fillStyle = COLORS.bed;
    ctx.fill();
    ctx.lineWidth = lw;
    ctx.stroke();
  }
  for (const o of scenario.obstacles) {
    ctx.beginPath();
    ctx.arc(X(o.p[0]), Y(o.p[1]), view.k * 3.2, 0, Math.PI * 2);
    ctx.fillStyle = COLORS.crown;
    ctx.fill();
    ctx.lineWidth = lw * 0.8;
    ctx.strokeStyle = COLORS.ink;
    ctx.setLineDash([lw * 2, lw * 2]);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.beginPath();
    ctx.arc(X(o.p[0]), Y(o.p[1]), Math.max(3, view.k * o.r), 0, Math.PI * 2);
    ctx.fillStyle = COLORS.trunk;
    ctx.fill();
  }
  for (const d of drops) {
    ctx.beginPath();
    ctx.arc(X(d[0]), Y(d[1]), Math.max(5, view.k * 0.3), 0, Math.PI * 2);
    ctx.fillStyle = COLORS.packet;
    ctx.fill();
    ctx.lineWidth = lw;
    ctx.strokeStyle = COLORS.ink;
    ctx.stroke();
  }

  // The planned path, drawn ahead of the machine.
  const prog = s[STATE.progress];
  let i = 0;
  while (i < pathS.length - 1 && pathS[i] < prog) i++;
  ctx.beginPath();
  let started = false;
  for (let j = i; j < pathS.length && pathS[j] < prog + 32; j++) {
    const x = plan.path[3 * j], y = plan.path[3 * j + 1];
    if (!started) { ctx.moveTo(X(x), Y(y)); started = true; } else ctx.lineTo(X(x), Y(y));
  }
  ctx.lineWidth = lw;
  ctx.setLineDash([lw * 2.5, lw * 2]);
  ctx.strokeStyle = COLORS.path;
  ctx.stroke();
  ctx.setLineDash([]);

  // The tractor: printed body in packet orange, ink outline, deck as a bar.
  const x = s[STATE.x], y = s[STATE.y], hd = s[STATE.heading];
  ctx.save();
  ctx.translate(X(x), Y(y));
  ctx.rotate(-hd);
  ctx.scale(view.k, view.k);
  ctx.lineWidth = lw / view.k;
  ctx.strokeStyle = COLORS.ink;
  ctx.fillStyle = COLORS.ink;
  ctx.fillRect(0.38, -0.56, 0.5, 1.12);                       // deck
  ctx.beginPath();
  ctx.roundRect(-0.3, -0.45, 1.85, 0.9, 0.18);
  ctx.fillStyle = COLORS.packet;
  ctx.fill();
  ctx.stroke();
  ctx.fillStyle = COLORS.ink;
  ctx.fillRect(1.15, -0.2, 0.3, 0.4);                         // hood: shows the heading
  ctx.restore();

  // Readouts
  const mode = MODES[s[STATE.mode]] ?? "Idle";
  el("r-mode").textContent = stopped ? "Stopped" : s[STATE.done] ? "Done" : mode === "Auto" ? "Mowing" : mode;
  el("r-cov").textContent = `Cut ${(s[STATE.coverage] * 100).toFixed(1)}%`;
  const t = Math.floor(s[STATE.t]);
  el("r-time").textContent = `${Math.floor(t / 60)}:${String(t % 60).padStart(2, "0")}`;
  el("r-fix").textContent = s[STATE.posSigma] < 0.05 ? "RTK fix" : "RTK float";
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
  shade = new Uint8Array(plan.raster.w * plan.raster.h);
  prevRaster = new Uint8Array(shade.length);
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

  // Start mowing when the packet is on screen, unless the visitor prefers less motion.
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
