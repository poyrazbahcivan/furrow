// Furrow ops console. Two sources behind one interface:
//   sim: the real Furrow core in WebAssembly, with a simulated remote;
//   kit: the mower's own WebSocket telemetry (firmware/app-esp32s3/src/net.cpp), commands and /mission.
import { loadFurrow, STATE, EVENTS } from "../sim/furrow.mjs";

const $ = (id) => document.getElementById(id);
const canvas = $("map");
const ctx = canvas.getContext("2d");

const MODE = ["Idle", "Aligning", "Mowing", "Paused", "Done", "Fault"];
const SAFETY = ["Self test", "Safe, not armed", "Armed", "Stopped", "Fault"];
const PAUSE = [[1, "paused by operator"], [2, "obstacle ahead"], [4, "positioning degraded"], [8, "position lost"],
  [16, "waiting for the safety computer to arm"], [32, "blocked, no safe way around"]];
const FAULT = [[1, "geofence"], [2, "position estimate"], [4, "steering not following"], [8, "pedal not following"]];
const CAUSE = [[1, "e-stop pressed on the machine"], [2, "e-stop pressed on the remote"], [4, "remote radio link lost"],
  [8, "bumper hit"], [16, "tilt over limit"], [32, "navigation computer silent"], [64, "supply voltage low"],
  [128, "dead-man released"], [256, "navigation requested a stop"], [4096, "e-stop channels disagree"],
  [8192, "drive switch welded or open"], [16384, "self test failed"]];
const bits = (v, table) => table.filter(([b]) => v & b).map(([, s]) => s);

const COLORS = { ground: "#e9e4d6", grass: "#4c7431", cutA: "#9ccb6c", cutB: "#7fb052", ink: "#141414",
  bed: "#8a5a3b", crown: "rgba(45,83,40,0.42)", trunk: "#3b2a1c", packet: "#ff5f00", trail: "#141414", draft: "#ff5f00" };
const SPEEDS = [1, 10, 40];

// ------------------------------------------------------------------ shared state
const st = {
  source: "sim", tool: "drop", speedIdx: 1, running: false,
  scenario: null, plan: null, pathS: null, shade: null, prev: null,
  drops: [], draft: [], trail: [], view: null,
  last: { mode: -1, safety: -1, pause: 0, fault: 0, causes: 0 },
  t0: performance.now(), kit: null,
};
let sim;

// ------------------------------------------------------------------ event log
function log(text, tone = "") {
  const ol = $("log");
  ol.querySelector(".empty")?.remove();
  const li = document.createElement("li");
  if (tone) li.dataset.tone = tone;
  const t = st.source === "sim" && sim ? sim.state()[STATE.t] : (performance.now() - st.t0) / 1000;
  const time = document.createElement("time");
  time.textContent = `${Math.floor(t / 60)}:${String(Math.floor(t % 60)).padStart(2, "0")}`;
  const span = document.createElement("span");
  span.textContent = text;
  li.append(time, span);
  ol.prepend(li);
  while (ol.children.length > 60) ol.lastChild.remove();
}
function clearLog() {
  $("log").innerHTML = '<li class="empty">Nothing yet. Events appear here as they happen.</li>';
}

// ------------------------------------------------------------------ a normalised snapshot from either source
function snapshot() {
  if (st.source === "sim") {
    const s = sim.state();
    return { t: s[STATE.t], x: s[STATE.x], y: s[STATE.y], heading: s[STATE.heading], mode: s[STATE.mode],
      pause: s[STATE.pause], fault: s[STATE.fault], safety: s[STATE.safetyState], causes: s[STATE.causes],
      speed: Math.abs(s[STATE.speedCmd]), steer: s[STATE.steer], xte: s[STATE.xte], fence: s[STATE.fenceDistance],
      cov: s[STATE.coverage], sigma: s[STATE.posSigma], progress: s[STATE.progress], done: s[STATE.done] === 1,
      sweep: s[STATE.sweepAngle], linkOk: true };
  }
  const k = st.kit?.last;
  if (!k) return null;
  return { t: k.t, x: k.e, y: k.n, heading: k.psi, mode: k.mode, pause: k.pause, fault: k.fault,
    safety: k.safety?.state ?? 0, causes: k.safety?.causes ?? 0, speed: Math.abs(k.v), steer: k.steer, xte: k.xte,
    fence: k.fenceD, cov: NaN, sigma: k.sigma, progress: k.progress, done: k.mode === 4, sweep: 0,
    linkOk: performance.now() - st.kit.lastAt < 1500, gnss: k.gnss };
}

// ------------------------------------------------------------------ status block, values, transitions
function describe(s) {
  if (!s) return { word: "No data", why: "Waiting for telemetry from the mower.", tone: "warn" };
  if (!s.linkOk) return { word: "Link lost", why: "No telemetry for over a second. The mower keeps its own safety; check the remote.", tone: "stop" };
  if (s.safety === 4) return { word: "Fault", why: `Safety computer: ${bits(s.causes, CAUSE).join(", ") || "internal fault"}. Power cycle needed.`, tone: "stop" };
  if (s.safety === 3) return { word: "Stopped", why: `${cap(bits(s.causes, CAUSE).join(", ") || "protective stop")}. Clear it, then reset and arm on the remote.`, tone: "stop" };
  if (s.mode === 5) return { word: "Fault", why: `Navigation fault: ${bits(s.fault, FAULT).join(", ")}.`, tone: "stop" };
  if (s.done) return { word: "Done", why: "Mission complete. Blades off, machine parked.", tone: "ok" };
  if (s.mode === 3) return { word: "Paused", why: cap(bits(s.pause, PAUSE).join(", ") || "paused"), tone: "warn" };
  if (s.mode === 2) return { word: "Mowing", why: "Following the plan.", tone: "ok" };
  if (s.mode === 1) return { word: "Aligning", why: "Short straight drive to find heading.", tone: "ok" };
  if (s.safety === 1) return { word: "Ready", why: "Safe and not armed. Arm with the remote to start.", tone: "idle" };
  return { word: MODE[s.mode] ?? "Idle", why: "Plan a lawn, then start the mission.", tone: "idle" };
}
const cap = (t) => t.charAt(0).toUpperCase() + t.slice(1);

function transitions(s) {
  if (!s) return;
  const l = st.last;
  if (s.safety !== l.safety) {
    const why = bits(s.causes, CAUSE).join(", ");
    log(`Safety: ${SAFETY[s.safety] ?? s.safety}${s.safety >= 3 && why ? `, ${why}` : ""}`, s.safety >= 3 ? "stop" : "");
  }
  if (s.mode !== l.mode) log(`Mode: ${MODE[s.mode] ?? s.mode}`, s.mode === 5 ? "stop" : "");
  const newPause = s.pause & ~l.pause;
  if (newPause) log(`Paused: ${bits(newPause, PAUSE).join(", ")}`, "warn");
  if (s.done && !l.done) log("Mission complete", "");
  Object.assign(l, { mode: s.mode, safety: s.safety, pause: s.pause, fault: s.fault, causes: s.causes, done: s.done });
}

function render(s) {
  const d = describe(s);
  const box = $("state");
  if ($("state-word").textContent !== d.word) $("state-word").textContent = d.word;
  if ($("state-why").textContent !== d.why) $("state-why").textContent = d.why;
  box.dataset.tone = d.tone;
  if (!s) return;
  $("v-safety").textContent = SAFETY[s.safety] ?? "Unknown";
  $("v-fix").textContent = s.gnss ? `${["None", "Single", "RTK float", "RTK fix"][s.gnss.fix] ?? "?"}, ${s.gnss.sats} sats`
    : s.sigma < 0.05 ? "RTK fix" : s.sigma < 0.5 ? "RTK float" : "Degraded";
  $("v-speed").textContent = s.speed.toFixed(2);
  $("v-steer").textContent = (s.steer * 180 / Math.PI).toFixed(1);
  $("v-xte").textContent = Math.abs(s.xte).toFixed(2);
  $("v-fence").textContent = Number.isFinite(s.fence) ? s.fence.toFixed(1) : "n/a";
  $("v-cov").textContent = Number.isFinite(s.cov) ? (s.cov * 100).toFixed(1) : "n/a";
  const t = Math.floor(s.t);
  $("v-time").textContent = `${Math.floor(t / 60)}:${String(t % 60).padStart(2, "0")}`;
  const active = s.mode === 1 || s.mode === 2 || s.mode === 3;
  $("c-start").disabled = st.source === "sim" ? st.running && !s.done : active;
  $("c-pause").disabled = !(s.mode === 2 || s.mode === 3);
  $("c-pause").textContent = s.mode === 3 && s.pause & 1 ? "Resume" : "Pause";
  $("c-abort").disabled = !active;
}

// ------------------------------------------------------------------ map drawing
function bounds() {
  const pts = st.draft.length > 2 ? st.draft : st.scenario?.lawn.outer ?? [[0, 0], [30, 20]];
  const xs = pts.map((p) => p[0]), ys = pts.map((p) => p[1]);
  return [Math.min(...xs) - 3, Math.max(...xs) + 3, Math.min(...ys) - 3, Math.max(...ys) + 3];
}
function fit() {
  const r = canvas.getBoundingClientRect();
  const dpr = Math.min(devicePixelRatio || 1, 2);
  canvas.width = Math.max(1, Math.round(r.width * dpr));
  canvas.height = Math.max(1, Math.round(r.height * dpr));
  const [minX, maxX, minY, maxY] = st.drawing ? [-5, 45, -5, 35] : bounds();
  const k = Math.min(canvas.width / (maxX - minX), canvas.height / (maxY - minY));
  st.view = { k, dpr, ox: (canvas.width - k * (maxX - minX)) / 2 - k * minX, oy: (canvas.height + k * (maxY - minY)) / 2 + k * minY };
}
const X = (x) => st.view.ox + st.view.k * x;
const Y = (y) => st.view.oy - st.view.k * y;
function ring(pts) { ctx.beginPath(); pts.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y)))); ctx.closePath(); }

const hex = (c) => { const n = parseInt(c.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; };
const RGB = { grass: hex(COLORS.grass), a: hex(COLORS.cutA), b: hex(COLORS.cutB) };
function rasterImage(s) {
  const { w, h, mask } = st.plan.raster;
  if (!st.off || st.off.width !== w) { st.off = new OffscreenCanvas(w, h); st.octx = st.off.getContext("2d"); st.img = st.octx.createImageData(w, h); }
  const r = sim.raster(), d = st.img.data;
  // Shade newly cut cells by the direction the deck crossed them: alternating passes give the stripes.
  // Stripes: a straight pass (within 20 degrees of the sweep direction) lays the grass its way and
  // overwrites what was there, as a real deck does; turns and transits only shade grass not yet cut.
  const c = Math.cos(s.heading - s.sweep);
  const side = c >= 0 ? 1 : 2;
  const straight = Math.abs(c) > 0.94;
  for (let i = 0; i < r.length; i++) {
    if (r[i] !== st.prev[i] && (straight || !st.shade[i])) st.shade[i] = side;
    st.prev[i] = r[i];
    const o = i * 4;
    if (!mask[i]) { d[o + 3] = 0; continue; }
    const c = st.shade[i] === 1 ? RGB.a : st.shade[i] === 2 ? RGB.b : RGB.grass;
    d[o] = c[0]; d[o + 1] = c[1]; d[o + 2] = c[2]; d[o + 3] = 255;
  }
  st.octx.putImageData(st.img, 0, 0);
  return st.off;
}

function draw(s) {
  if (!st.view) return;
  const lw = Math.max(1.5, st.view.k * 0.07);
  ctx.fillStyle = COLORS.ground;
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  if (st.drawing) {
    drawGrid();
    if (st.draft.length) {
      ctx.beginPath();
      st.draft.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y))));
      if (st.draft.length > 2) { ctx.closePath(); ctx.fillStyle = "rgba(76,116,49,0.55)"; ctx.fill(); }
      ctx.lineWidth = lw * 1.4; ctx.strokeStyle = COLORS.ink; ctx.stroke();
      for (const [x, y] of st.draft) { ctx.beginPath(); ctx.arc(X(x), Y(y), 6 * st.view.dpr, 0, 7); ctx.fillStyle = COLORS.draft; ctx.fill(); ctx.stroke(); }
    }
    return;
  }
  if (!st.scenario) return;
  ring(st.scenario.lawn.outer);
  ctx.fillStyle = COLORS.grass; ctx.fill();
  if (st.source === "sim" && st.plan) {
    const { w, h, cell, ox, oy } = st.plan.raster;
    ctx.save(); ctx.imageSmoothingEnabled = false;
    ctx.translate(X(ox), Y(oy)); ctx.scale(st.view.k * cell, -st.view.k * cell);
    ctx.drawImage(rasterImage(s), 0, 0, w, h);
    ctx.restore();
  }
  ring(st.scenario.lawn.outer);
  ctx.lineWidth = lw * 1.4; ctx.strokeStyle = COLORS.ink; ctx.stroke();
  for (const g of st.scenario.noGo ?? []) { ring(g); ctx.fillStyle = COLORS.bed; ctx.fill(); ctx.lineWidth = lw; ctx.stroke(); }
  for (const o of st.scenario.obstacles ?? []) {
    ctx.beginPath(); ctx.arc(X(o.p[0]), Y(o.p[1]), st.view.k * 3.2, 0, 7); ctx.fillStyle = COLORS.crown; ctx.fill();
    ctx.beginPath(); ctx.arc(X(o.p[0]), Y(o.p[1]), Math.max(3, st.view.k * o.r), 0, 7); ctx.fillStyle = COLORS.trunk; ctx.fill();
  }
  for (const [x, y] of st.drops) {
    ctx.beginPath(); ctx.arc(X(x), Y(y), Math.max(5, st.view.k * 0.3), 0, 7);
    ctx.fillStyle = COLORS.packet; ctx.fill(); ctx.lineWidth = lw; ctx.strokeStyle = COLORS.ink; ctx.stroke();
  }
  // Whole plan faint, the next 30 m dashed and dark.
  if (st.plan) {
    const p = st.plan.path, n = p.length / 3;
    ctx.beginPath();
    for (let j = 0; j < n; j += 2) (j ? ctx.lineTo(X(p[3 * j]), Y(p[3 * j + 1])) : ctx.moveTo(X(p[0]), Y(p[1])));
    ctx.lineWidth = 1 * st.view.dpr; ctx.strokeStyle = "rgba(20,20,20,0.22)"; ctx.stroke();
    if (s) {
      let i = 0; while (i < n - 1 && st.pathS[i] < s.progress) i++;
      ctx.beginPath(); let first = true;
      for (let j = i; j < n && st.pathS[j] < s.progress + 30; j++) {
        first ? ctx.moveTo(X(p[3 * j]), Y(p[3 * j + 1])) : ctx.lineTo(X(p[3 * j]), Y(p[3 * j + 1])); first = false;
      }
      ctx.lineWidth = lw; ctx.setLineDash([lw * 2.5, lw * 2]); ctx.strokeStyle = COLORS.ink; ctx.stroke(); ctx.setLineDash([]);
    }
  }
  // Kit source: the driven track.
  if (st.source === "kit" && st.trail.length > 1) {
    ctx.beginPath(); st.trail.forEach(([x, y], i) => (i ? ctx.lineTo(X(x), Y(y)) : ctx.moveTo(X(x), Y(y))));
    ctx.lineWidth = lw * 1.2; ctx.strokeStyle = COLORS.trail; ctx.stroke();
  }
  if (s) drawMower(s.x, s.y, s.heading, lw);
}
function drawGrid() {
  ctx.strokeStyle = "rgba(20,20,20,0.12)"; ctx.lineWidth = 1;
  for (let x = -5; x <= 45; x += 5) { ctx.beginPath(); ctx.moveTo(X(x), Y(-5)); ctx.lineTo(X(x), Y(35)); ctx.stroke(); }
  for (let y = -5; y <= 35; y += 5) { ctx.beginPath(); ctx.moveTo(X(-5), Y(y)); ctx.lineTo(X(45), Y(y)); ctx.stroke(); }
}
function drawMower(x, y, hd, lw) {
  ctx.save(); ctx.translate(X(x), Y(y)); ctx.rotate(-hd); ctx.scale(st.view.k, st.view.k);
  ctx.lineWidth = lw / st.view.k; ctx.strokeStyle = COLORS.ink; ctx.fillStyle = COLORS.ink;
  ctx.fillRect(0.38, -0.56, 0.5, 1.12);
  ctx.beginPath(); ctx.roundRect(-0.3, -0.45, 1.85, 0.9, 0.18); ctx.fillStyle = COLORS.packet; ctx.fill(); ctx.stroke();
  ctx.fillStyle = COLORS.ink; ctx.fillRect(1.15, -0.2, 0.3, 0.4);
  ctx.restore();
}

// ------------------------------------------------------------------ simulator source
function loadScenario(sc) {
  st.scenario = sc;
  st.plan = sim.create(sc);
  const p = st.plan.path, n = p.length / 3;
  st.pathS = new Float32Array(n);
  for (let j = 1; j < n; j++) st.pathS[j] = st.pathS[j - 1] + Math.hypot(p[3 * j] - p[3 * j - 3], p[3 * j + 1] - p[3 * j - 2]);
  st.shade = new Uint8Array(st.plan.raster.w * st.plan.raster.h);
  st.prev = new Uint8Array(st.shade.length);
  st.drops = []; st.running = false;
  st.last = { mode: -1, safety: -1, pause: 0, fault: 0, causes: 0 };
  clearLog();
  const s = sim.state();
  log(`Planned ${s[STATE.mowableArea].toFixed(0)} m², ${s[STATE.pathLength].toFixed(0)} m of path, about ${Math.round(s[STATE.estimatedTime] / 60)} min`);
  fit();
}

// ------------------------------------------------------------------ mower source (WebSocket)
function connectKit(host, token) {
  st.kit?.ws?.close();
  const kit = { host, token, last: null, lastAt: 0, ws: null };
  st.kit = kit;
  st.trail = [];
  setLink("Connecting to the mower", "warn");
  let ws;
  try { ws = new WebSocket(`ws://${host}/ws`); } catch (e) { setLink("Cannot open a connection from this page", "stop"); return; }
  kit.ws = ws;
  ws.onopen = () => { setLink(`Connected to ${host}`, ""); log(`Connected to ${host}`); };
  ws.onmessage = (ev) => {
    let m; try { m = JSON.parse(ev.data); } catch { return; }
    if (typeof m.t === "number" && "mode" in m) {
      kit.last = m; kit.lastAt = performance.now();
      const tl = st.trail[st.trail.length - 1];
      if (!tl || Math.hypot(tl[0] - m.e, tl[1] - m.n) > 0.15) st.trail.push([m.e, m.n]);
      if (st.trail.length > 20000) st.trail.splice(0, 5000);
    } else if (m.ok === false) log(`Mower refused: ${m.error}`, "stop");
    else if (m.ok && m.cmd) log(`Mower accepted: ${m.cmd}`);
  };
  ws.onclose = () => { if (st.kit === kit) setLink("Disconnected", "stop"); };
  ws.onerror = () => setLink(location.protocol === "https:" ? "Blocked: open this console over http on the mower's network" : "Could not reach the mower", "stop");
}
function kitCommand(cmd) {
  const k = st.kit;
  if (!k?.ws || k.ws.readyState !== 1) { log("Not connected to the mower", "stop"); return; }
  k.ws.send(JSON.stringify({ token: k.token, cmd }));
}
function setLink(text, tone) {
  $("link-text").textContent = text;
  if (tone) $("link").dataset.tone = tone; else delete $("link").dataset.tone;
}

// ------------------------------------------------------------------ controls
function command(cmd) {
  if (st.source === "kit") return kitCommand(cmd);
  const s = sim.state();
  if (cmd === "start") {
    if (s[STATE.done] || s[STATE.t] > 0) loadScenario(st.scenario);
    st.running = true; log("Mission started");
  } else if (cmd === "pause") { sim.event(EVENTS.pause); log("Pause requested"); }
  else if (cmd === "resume") { sim.event(EVENTS.resume); log("Resume requested"); }
  else if (cmd === "abort") { sim.event(EVENTS.pause); st.running = false; log("Mission aborted", "warn"); }
}
$("c-start").onclick = () => command("start");
$("c-pause").onclick = () => command($("c-pause").textContent === "Resume" ? "resume" : "pause");
$("c-abort").onclick = () => command("abort");

$("r-estop").onclick = () => { sim.event(EVENTS.estop); log("Remote: e-stop pressed", "stop"); };
$("r-arm").onclick = () => {
  // Release the mushroom, one press clears the latched stop, a second press arms.
  sim.event(EVENTS.estopRelease); sim.event(EVENTS.remoteRestore);
  sim.advance(0.2); sim.event(EVENTS.ack);
  sim.advance(0.3); sim.event(EVENTS.ack);
  sim.advance(0.3); sim.event(EVENTS.resume);
  log("Remote: reset and arm");
};
let linkDown = false;
$("r-link").onclick = () => {
  linkDown = !linkDown;
  sim.event(linkDown ? EVENTS.remoteLoss : EVENTS.remoteRestore);
  $("r-link").textContent = linkDown ? "Restore radio link" : "Drop radio link";
  log(linkDown ? "Remote: radio link dropped" : "Remote: radio link restored", linkDown ? "stop" : "");
};

function setTool(tool) {
  st.tool = tool;
  st.drawing = tool === "draw";
  $("t-drop").setAttribute("aria-pressed", String(tool === "drop"));
  $("t-draw").setAttribute("aria-pressed", String(tool === "draw"));
  $("t-plan").hidden = tool !== "draw";
  $("t-plan").disabled = st.draft.length < 3;
  const hint = $("map-hint");
  hint.hidden = tool !== "draw";
  hint.textContent = "Tap the lawn corners in order. The grid is 5 m. Then plan it.";
  if (tool === "draw") { st.draft = []; st.running = false; }
  fit();
}
$("t-drop").onclick = () => setTool("drop");
$("t-draw").onclick = () => setTool(st.tool === "draw" ? "drop" : "draw");
$("t-plan").onclick = () => {
  let pts = st.draft.slice();
  const area = pts.reduce((a, p, i) => { const q = pts[(i + 1) % pts.length]; return a + p[0] * q[1] - q[0] * p[1]; }, 0) / 2;
  if (area < 0) pts.reverse();                       // the planner wants the outer ring counter-clockwise
  if (Math.abs(area) < 40) { log("Lawn too small to plan (under 40 m²)", "warn"); return; }
  const cx = pts.reduce((a, p) => a + p[0], 0) / pts.length, cy = pts.reduce((a, p) => a + p[1], 0) / pts.length;
  const [sx, sy] = pts[0];
  const d = Math.hypot(cx - sx, cy - sy) || 1;
  const start = { p: [sx + (cx - sx) * 2.5 / d, sy + (cy - sy) * 2.5 / d], heading: Math.atan2(cy - sy, cx - sx) };
  const sc = { name: "drawn lawn", seed: Date.now() % 100000, duration: 7200, lawn: { outer: pts }, noGo: [], obstacles: [], canopies: [], start, tracker: "pure_pursuit", dualAntenna: true };
  try {
    st.drawing = false;
    loadScenario(sc);
    setTool("drop");
  } catch (e) {
    st.drawing = true;
    log(`Could not plan this shape: ${e.message.replace(/^planner: /, "")}`, "warn");
  }
};
$("t-speed").onclick = () => { st.speedIdx = (st.speedIdx + 1) % SPEEDS.length; $("t-speed").textContent = `Sim speed ${SPEEDS[st.speedIdx]}x`; };

canvas.addEventListener("pointerdown", (e) => {
  const r = canvas.getBoundingClientRect();
  const x = ((e.clientX - r.left) * st.view.dpr - st.view.ox) / st.view.k;
  const y = (st.view.oy - (e.clientY - r.top) * st.view.dpr) / st.view.k;
  if (st.drawing) {
    st.draft.push([Math.round(x * 2) / 2, Math.round(y * 2) / 2]);
    $("t-plan").disabled = st.draft.length < 3;
    return;
  }
  if (st.source === "sim" && st.tool === "drop") {
    sim.addObstacle(x, y, 0.3);
    st.drops.push([x, y]);
    log(`Obstacle placed at ${x.toFixed(1)}, ${y.toFixed(1)} m`);
  }
});

// ------------------------------------------------------------------ source switching and dialogs
function setSource(src) {
  document.querySelectorAll(".source button").forEach((b) => b.setAttribute("aria-checked", String(b.dataset.source === src)));
  st.source = src;
  const kit = src === "kit";
  $("remote").hidden = kit;
  $("t-drop").disabled = kit; $("t-draw").disabled = kit; $("t-speed").disabled = kit;
  $("m-send").disabled = !kit;
  $("c-start").textContent = kit ? "Start" : "Start mission";
  clearLog();
  if (kit) {
    st.kit?.ws?.close();
    setLink("Not connected", "warn");
    const saved = (() => { try { return JSON.parse(localStorage.getItem("furrow-kit") || "null"); } catch { return null; } })();
    if (saved) { $("kit-host").value = saved.host; $("kit-token").value = saved.token; $("kit-remember").checked = true; }
    $("kit-error").hidden = true;
    $("kit-dialog").showModal();
  } else {
    st.kit?.ws?.close(); st.kit = null;
    setLink("Simulator ready", "");
    loadScenario(st.scenario);
  }
}
document.querySelectorAll(".source button").forEach((b) => (b.onclick = () => b.dataset.source !== st.source && setSource(b.dataset.source)));

$("kit-dialog").addEventListener("close", () => {
  if ($("kit-dialog").returnValue !== "connect") { if (!st.kit) setSource("sim"); return; }
  const host = $("kit-host").value.trim(), token = $("kit-token").value.trim();
  try {
    if ($("kit-remember").checked) localStorage.setItem("furrow-kit", JSON.stringify({ host, token }));
    else localStorage.removeItem("furrow-kit");
  } catch {}
  connectKit(host, token);
});

$("t-mission").onclick = () => {
  const saved = (() => { try { return JSON.parse(localStorage.getItem("furrow-origin") || "null"); } catch { return null; } })();
  if (saved) { $("m-lat").value = saved.lat; $("m-lon").value = saved.lon; $("m-h").value = saved.h; }
  $("m-error").hidden = true;
  $("mission-dialog").showModal();
};
function missionBytes() {
  const lat = Number($("m-lat").value), lon = Number($("m-lon").value), h = Number($("m-h").value);
  if (!(Math.abs(lat) <= 90 && Math.abs(lon) <= 180 && Number.isFinite(h))) throw new Error("Enter the base station's latitude, longitude and height.");
  try { localStorage.setItem("furrow-origin", JSON.stringify({ lat, lon, h })); } catch {}
  return sim.mission(lat, lon, h);
}
function missionError(msg) { $("m-error").textContent = msg; $("m-error").hidden = false; }
$("m-download").addEventListener("click", (e) => {
  e.preventDefault();
  try {
    const b = missionBytes();
    const a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([b], { type: "application/octet-stream" }));
    a.download = `${(st.scenario.name || "lawn").replace(/\W+/g, "-")}.frwm`;
    a.click();
    URL.revokeObjectURL(a.href);
    log(`Mission file saved, ${(b.length / 1024).toFixed(0)} KB`);
  } catch (err) { missionError(err.message); }
});
$("m-send").addEventListener("click", async (e) => {
  e.preventDefault();
  if (!st.kit) return missionError("Connect to the mower first.");
  let b;
  try { b = missionBytes(); } catch (err) { return missionError(err.message); }
  $("m-send").setAttribute("aria-busy", "true");
  try {
    const r = await fetch(`http://${st.kit.host}/mission`, { method: "POST", headers: { Authorization: `Bearer ${st.kit.token}`, "Content-Type": "application/octet-stream" }, body: b });
    const j = await r.json().catch(() => ({}));
    if (!r.ok || j.ok === false) throw new Error(j.error || `HTTP ${r.status}`);
    log("Mission sent and accepted by the mower");
    $("mission-dialog").close();
  } catch (err) {
    missionError(`The mower did not accept it: ${err.message}.`);
  } finally { $("m-send").removeAttribute("aria-busy"); }
});

// ------------------------------------------------------------------ main loop
let lastFrame = performance.now();
function frame(now) {
  const dt = Math.min(0.05, (now - lastFrame) / 1000);
  lastFrame = now;
  if (st.source === "sim" && sim && st.running && !st.drawing) {
    if (!sim.advance(dt * SPEEDS[st.speedIdx])) st.running = false;
  }
  const s = st.drawing ? null : sim && (st.source === "sim" || st.kit) ? snapshot() : null;
  if (!st.drawing) { transitions(s); render(s); }
  draw(s);
  requestAnimationFrame(frame);
}

async function main() {
  clearLog();
  const [f, sc] = await Promise.all([
    loadFurrow(new URL("../sim/furrow.wasm", import.meta.url)),
    fetch(new URL("../sim/backyard.json", import.meta.url)).then((r) => r.json()),
  ]);
  sim = f;
  loadScenario(sc);
  new ResizeObserver(fit).observe(canvas);
  requestAnimationFrame(frame);
}
main().catch((e) => { setLink("Simulator failed to load", "stop"); console.error(e); });

if ("serviceWorker" in navigator && location.protocol !== "file:") navigator.serviceWorker.register("sw.js").catch(() => {});
