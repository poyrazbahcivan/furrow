// Shared lawn painter for the site and the ops console. Drawn like the printed planting diagram:
// uncut grass, cut ground in one flat tone (from the simulator's coverage raster, so turns, laps
// and detours show exactly where the deck went), and each straight pass driven so far as a flat
// band one deck wide, alternating two greens by direction: the mowing stripes.
export const LAWN = {
  ground: "#e9e4d6", grass: "#4c7431", cut: "#86b75a", stripeA: "#a3d072", stripeB: "#6f9f45",
  ink: "#141414", bed: "#8a5a3b", crown: "rgba(45,83,40,0.42)", trunk: "#3b2a1c", packet: "#ff5f00",
};
const FLAG_SWATH = 16;
const DECK = 1.07; // m, 42 in deck: the band width of a pass

const hex = (c) => { const n = parseInt(c.slice(1), 16); return [(n >> 16) & 255, (n >> 8) & 255, n & 255]; };

export class LawnPainter {
  constructor(plan) {
    this.plan = plan;
    const p = plan.path, n = p.length / 3;
    this.s = new Float32Array(n);
    for (let j = 1; j < n; j++) this.s[j] = this.s[j - 1] + Math.hypot(p[3 * j] - p[3 * j - 3], p[3 * j + 1] - p[3 * j - 2]);
    // Straight passes as index runs [from, to].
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
    this.rgb = hex(LAWN.cut);
  }

  // Index of the path point at arc length `progress`.
  indexAt(progress) {
    let lo = 0, hi = this.s.length - 1;
    while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (this.s[mid] <= progress) lo = mid; else hi = mid - 1; }
    return lo;
  }

  paint(ctx, X, Y, k, raster, progress, sweep, lawnRing) {
    const { w, h, cell, ox, oy, mask } = this.plan.raster;
    // 1. Cut ground, one flat tone.
    const d = this.img.data, [r, g, b] = this.rgb;
    // Display-only closing: a cell surrounded by cut cells (6 of 8) prints as cut, so single-cell
    // slivers between deck footprints do not read as marks. Coverage figures use the raw raster.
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
      ctx.strokeStyle = dir >= 0 ? LAWN.stripeA : LAWN.stripeB;
      ctx.beginPath();
      ctx.moveTo(X(p[3 * a]), Y(p[3 * a + 1]));
      for (let j = a + 1; j <= end; j++) ctx.lineTo(X(p[3 * j]), Y(p[3 * j + 1]));
      ctx.stroke();
    }
    ctx.restore();
  }
}
