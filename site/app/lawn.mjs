// Shared map drawing for the site and the ops console ("mission control" world).
// Colours come from the CSS tokens (tokens.css), so the map follows the light and dark themes.
// The lawn is drawn as an instrument map: uncut lawn, cut ground in one flat tone from the
// simulator's coverage raster, and each straight pass driven so far as a band one deck wide,
// alternating two tones by direction (the mowing stripes), over a 5 m survey grid.
const FLAG_SWATH = 16;
const DECK = 1.07; // m, 42 in deck: the band width of a pass

const VARS = ["map-bg", "map-grid", "map-ink", "lawn", "cut", "stripe-a", "stripe-b", "bed", "crown", "trunk",
  "mower", "path", "accent", "warn", "stop", "surface", "ink", "muted", "line"];

/** Read the map palette from the CSS tokens on `el` (defaults to the root element). */
export function palette(el = document.documentElement) {
  const cs = getComputedStyle(el);
  const p = {};
  for (const v of VARS) p[v.replace(/-(\w)/g, (_, c) => c.toUpperCase())] = cs.getPropertyValue(`--${v}`).trim();
  return p;
}

/** Calls fn whenever the theme can have changed (device setting or a manual choice). */
export function onThemeChange(fn) {
  matchMedia("(prefers-color-scheme: dark)").addEventListener("change", fn);
  new MutationObserver(fn).observe(document.documentElement, { attributes: true, attributeFilter: ["data-theme"] });
}

function rgb(c) {
  const m = c.match(/^#([0-9a-f]{6})$/i);
  if (m) { const n = parseInt(m[1], 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; }
  const r = c.match(/\d+(\.\d+)?/g) || [0, 0, 0];
  return [+r[0], +r[1], +r[2]];
}

export class LawnPainter {
  constructor(plan) {
    this.plan = plan;
    const p = plan.path, n = p.length / 3;
    this.s = new Float32Array(n);
    for (let j = 1; j < n; j++) this.s[j] = this.s[j - 1] + Math.hypot(p[3 * j] - p[3 * j - 3], p[3 * j + 1] - p[3 * j - 2]);
    this.runs = [];
    let a = -1;
    for (let j = 0; j <= n; j++) {
      const sw = j < n && (p[3 * j + 2] & FLAG_SWATH);
      if (sw && a < 0) a = j;
      if (!sw && a >= 0) { if (j - 1 > a) this.runs.push([a, j - 1]); a = -1; }
    }
    const { w, h } = plan.raster;
    this.off = new OffscreenCanvas(w, h);
    this.octx = this.off.getContext("2d");
    this.img = this.octx.createImageData(w, h);
  }

  indexAt(progress) {
    let lo = 0, hi = this.s.length - 1;
    while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (this.s[mid] <= progress) lo = mid; else hi = mid - 1; }
    return lo;
  }

  paint(ctx, X, Y, k, raster, progress, sweep, lawnRing, pal) {
    const { w, h, cell, ox, oy, mask } = this.plan.raster;
    // 1. Cut ground, one flat tone. Display-only closing: a cell surrounded by cut cells (6 of 8)
    //    prints as cut, so single-cell slivers do not read as marks. Coverage uses the raw raster.
    const d = this.img.data, [r, g, b] = rgb(pal.cut);
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        const i = y * w + x, o = i * 4;
        let on = raster[i];
        if (!on && mask[i] && x > 0 && y > 0 && x < w - 1 && y < h - 1) {
          const n = raster[i - w - 1] + raster[i - w] + raster[i - w + 1] + raster[i - 1] + raster[i + 1]
            + raster[i + w - 1] + raster[i + w] + raster[i + w + 1];
          on = n >= 6;
        }
        if (on && mask[i]) { d[o] = r; d[o + 1] = g; d[o + 2] = b; d[o + 3] = 255; } else d[o + 3] = 0;
      }
    }
    this.octx.putImageData(this.img, 0, 0);
    ctx.save();
    lawnRing();
    ctx.clip();
    ctx.save();
    ctx.imageSmoothingEnabled = false;
    ctx.translate(X(ox), Y(oy));
    ctx.scale(k * cell, -k * cell);
    ctx.drawImage(this.off, 0, 0, w, h);
    ctx.restore();

    // 2. Stripes: every pass already driven, as a flat band, square-ended.
    const p = this.plan.path;
    const upto = this.indexAt(progress);
    ctx.lineCap = "butt";
    ctx.lineJoin = "round";
    ctx.lineWidth = DECK * k;
    for (const [a, z] of this.runs) {
      if (a >= upto) break;
      const end = Math.min(z, upto);
      const dir = Math.cos(Math.atan2(p[3 * end + 1] - p[3 * a + 1], p[3 * end] - p[3 * a]) - sweep);
      ctx.strokeStyle = dir >= 0 ? pal.stripeA : pal.stripeB;
      ctx.beginPath();
      ctx.moveTo(X(p[3 * a]), Y(p[3 * a + 1]));
      for (let j = a + 1; j <= end; j++) ctx.lineTo(X(p[3 * j]), Y(p[3 * j + 1]));
      ctx.stroke();
    }
    ctx.restore();
  }
}

/** 5 m survey grid over the whole canvas, 10 m lines stronger. */
export function drawGrid(ctx, view, W, H, pal) {
  const k = view.k, dpr = view.dpr;
  const x0 = Math.floor(-view.ox / k / 5) * 5, x1 = Math.ceil((W - view.ox) / k / 5) * 5;
  const y0 = Math.floor((view.oy - H) / k / 5) * 5, y1 = Math.ceil(view.oy / k / 5) * 5;
  ctx.lineWidth = dpr;
  ctx.strokeStyle = pal.mapGrid;
  for (let x = x0; x <= x1; x += 5) {
    ctx.globalAlpha = x % 10 === 0 ? 1 : 0.5;
    const px = Math.round(view.ox + k * x) + 0.5;
    ctx.beginPath(); ctx.moveTo(px, 0); ctx.lineTo(px, H); ctx.stroke();
  }
  for (let y = y0; y <= y1; y += 5) {
    ctx.globalAlpha = y % 10 === 0 ? 1 : 0.5;
    const py = Math.round(view.oy - k * y) + 0.5;
    ctx.beginPath(); ctx.moveTo(0, py); ctx.lineTo(W, py); ctx.stroke();
  }
  ctx.globalAlpha = 1;
}

/** Scale bar and north mark, drawn last so the lawn never covers them. */
export function drawScale(ctx, view, W, H, pal) {
  const k = view.k, dpr = view.dpr;
  const len = 10 * k, bx = 14 * dpr, by = H - 14 * dpr;
  ctx.font = `500 ${11 * dpr}px "IBM Plex Mono", ui-monospace, monospace`;
  ctx.fillStyle = pal.mapBg; ctx.globalAlpha = 0.85;
  ctx.fillRect(bx - 6 * dpr, by - 18 * dpr, len + ctx.measureText("10 m").width + 18 * dpr, 24 * dpr);
  ctx.globalAlpha = 1;
  ctx.strokeStyle = pal.mapInk; ctx.lineWidth = 1.5 * dpr;
  ctx.beginPath(); ctx.moveTo(bx, by - 5 * dpr); ctx.lineTo(bx, by); ctx.lineTo(bx + len, by); ctx.lineTo(bx + len, by - 5 * dpr); ctx.stroke();
  ctx.fillStyle = pal.mapInk;
  ctx.font = `500 ${11 * dpr}px "IBM Plex Mono", ui-monospace, monospace`;
  ctx.textBaseline = "bottom";
  ctx.fillText("10 m", bx + len + 6 * dpr, by + dpr);
  const nx = W - 18 * dpr, ny = 14 * dpr;
  ctx.beginPath(); ctx.moveTo(nx, ny); ctx.lineTo(nx - 5 * dpr, ny + 12 * dpr); ctx.lineTo(nx + 5 * dpr, ny + 12 * dpr); ctx.closePath(); ctx.fill();
  ctx.textAlign = "center"; ctx.textBaseline = "top";
  ctx.fillText("N", nx, ny + 15 * dpr);
  ctx.textAlign = "start"; ctx.textBaseline = "alphabetic";
}

/** Static scene over the painted lawn: boundary, no-go beds and trees (crown and trunk). */
export function drawScene(ctx, X, Y, view, scenario, pal, ring) {
  const dpr = view.dpr;
  ring(scenario.lawn.outer);
  ctx.lineWidth = 1.5 * dpr; ctx.strokeStyle = pal.mapInk; ctx.stroke();
  for (const g of scenario.noGo ?? []) {
    ring(g); ctx.fillStyle = pal.bed; ctx.fill(); ctx.lineWidth = dpr; ctx.strokeStyle = pal.mapInk; ctx.stroke();
  }
  for (const o of scenario.obstacles ?? []) {
    ctx.beginPath(); ctx.arc(X(o.p[0]), Y(o.p[1]), view.k * 3.2, 0, Math.PI * 2);
    ctx.fillStyle = pal.crown; ctx.fill();
    ctx.setLineDash([3 * dpr, 3 * dpr]); ctx.lineWidth = dpr; ctx.strokeStyle = pal.mapInk; ctx.stroke(); ctx.setLineDash([]);
    ctx.beginPath(); ctx.arc(X(o.p[0]), Y(o.p[1]), Math.max(2.5 * dpr, view.k * o.r), 0, Math.PI * 2);
    ctx.fillStyle = pal.trunk; ctx.fill();
  }
}

/** Obstacles dropped by the visitor or reported by the mower: amber diamonds. */
export function drawDrops(ctx, X, Y, view, drops, pal) {
  const s = Math.max(6 * view.dpr, view.k * 0.4);
  for (const [x, y] of drops) {
    ctx.save(); ctx.translate(X(x), Y(y)); ctx.rotate(Math.PI / 4);
    ctx.fillStyle = pal.warn; ctx.fillRect(-s / 2, -s / 2, s, s);
    ctx.lineWidth = view.dpr; ctx.strokeStyle = pal.mapBg; ctx.strokeRect(-s / 2, -s / 2, s, s);
    ctx.restore();
  }
}

/** The plan ahead of the machine: accent dashes over a map-coloured casing. */
export function drawPlanAhead(ctx, X, Y, view, path, pathS, progress, metres, pal) {
  const n = pathS.length;
  let i = 0;
  while (i < n - 1 && pathS[i] < progress) i++;
  ctx.beginPath();
  let first = true;
  for (let j = i; j < n && pathS[j] < progress + metres; j++) {
    if (first) { ctx.moveTo(X(path[3 * j]), Y(path[3 * j + 1])); first = false; } else ctx.lineTo(X(path[3 * j]), Y(path[3 * j + 1]));
  }
  const dpr = view.dpr;
  ctx.lineCap = "round"; ctx.lineJoin = "round";
  ctx.lineWidth = 4.5 * dpr; ctx.strokeStyle = pal.mapBg; ctx.globalAlpha = 0.55; ctx.stroke(); ctx.globalAlpha = 1;
  ctx.lineWidth = 2 * dpr; ctx.setLineDash([6 * dpr, 5 * dpr]); ctx.strokeStyle = pal.path; ctx.stroke(); ctx.setLineDash([]);
}

/** The tractor, to scale: body, deck across the front, accent heading mark. */
export function drawMower(ctx, X, Y, view, x, y, heading, pal) {
  const k = view.k;
  ctx.save();
  ctx.translate(X(x), Y(y));
  ctx.rotate(-heading);
  ctx.scale(k, k);
  ctx.fillStyle = pal.mower; ctx.strokeStyle = pal.mapBg; ctx.lineWidth = 1.5 * view.dpr / k;
  ctx.beginPath(); ctx.roundRect(0.3, -0.56, 0.42, 1.12, 0.08); ctx.fill(); ctx.stroke();
  ctx.beginPath(); ctx.roundRect(-0.35, -0.42, 1.8, 0.84, 0.2); ctx.fill(); ctx.stroke();
  ctx.fillStyle = pal.accent;
  ctx.beginPath(); ctx.moveTo(1.4, 0); ctx.lineTo(0.95, -0.28); ctx.lineTo(0.95, 0.28); ctx.closePath(); ctx.fill();
  ctx.restore();
}
