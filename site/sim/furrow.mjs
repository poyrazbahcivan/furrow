// Furrow simulator loader (browser and Node). A minimal WASI shim: the core only needs clocks,
// random bytes for nothing security-related, and stdout for diagnostics.
export const STATE = {
  t: 0, x: 1, y: 2, heading: 3, ex: 4, ey: 5, eheading: 6, speedCmd: 7, steer: 8, mode: 9, pause: 10,
  fault: 11, safetyState: 12, causes: 13, blades: 14, xte: 15, coverage: 16, posSigma: 17,
  fenceDistance: 18, progress: 19, done: 20, driveEnabled: 21, pto: 22, pedalHold: 23,
  mowableArea: 24, pathLength: 25, estimatedTime: 26, fencePOut: 27, sweepAngle: 28,
};
export const MODES = ["Idle", "Align", "Auto", "Paused", "Done", "Fault"];
export const SAFETY_STATES = ["Self test", "Safe", "Armed", "Stopped", "Fault"];
export const EVENTS = { estop: 0, estopRelease: 1, remoteLoss: 2, remoteRestore: 3, appHang: 4, pause: 5, resume: 6, ack: 7 };

function wasiShim(getMemory) {
  const dec = new TextDecoder();
  let line = "";
  const view = () => new DataView(getMemory().buffer);
  return {
    fd_write(fd, iovs, n, nwritten) {
      let total = 0;
      for (let i = 0; i < n; i++) {
        const p = view().getUint32(iovs + 8 * i, true), len = view().getUint32(iovs + 8 * i + 4, true);
        line += dec.decode(new Uint8Array(getMemory().buffer, p, len));
        total += len;
      }
      const parts = line.split("\n");
      line = parts.pop();
      for (const l of parts) console.log("[furrow]", l);
      view().setUint32(nwritten, total, true);
      return 0;
    },
    fd_close: () => 0, fd_seek: () => 70, fd_read: () => 52, fd_fdstat_get: () => 0,
    fd_prestat_get: () => 8, fd_prestat_dir_name: () => 28,
    environ_sizes_get(c, s) { view().setUint32(c, 0, true); view().setUint32(s, 0, true); return 0; },
    environ_get: () => 0,
    args_sizes_get(c, s) { view().setUint32(c, 0, true); view().setUint32(s, 0, true); return 0; },
    args_get: () => 0,
    clock_time_get(id, prec, out) { view().setBigUint64(out, BigInt(Math.round(performance.now() * 1e6)), true); return 0; },
    random_get(p, n) { crypto.getRandomValues(new Uint8Array(getMemory().buffer, p, n)); return 0; },
    proc_exit(code) { throw new Error(`furrow wasm exited (${code})`); },
    sched_yield: () => 0,
  };
}

export async function loadFurrow(source) {
  let memory;
  const imports = { wasi_snapshot_preview1: wasiShim(() => memory) };
  const { instance } = typeof source === "string" || source instanceof URL
    ? await WebAssembly.instantiateStreaming(fetch(source), imports)
    : await WebAssembly.instantiate(source, imports);
  const x = instance.exports;
  memory = x.memory;
  x._initialize?.();
  const enc = new TextEncoder(), dec = new TextDecoder();
  const cstr = (p) => { const b = new Uint8Array(memory.buffer, p); return dec.decode(b.subarray(0, b.indexOf(0))); };

  return {
    create(scenario) {
      const bytes = enc.encode(JSON.stringify(scenario) + "\0");
      const p = x.furrow_alloc(bytes.length);
      new Uint8Array(memory.buffer, p, bytes.length).set(bytes);
      const rc = x.furrow_create(p);
      x.furrow_free(p);
      if (rc !== 0) throw new Error(`planner: ${cstr(x.furrow_text())}`);
      const n = x.furrow_path_count();
      const path = new Float32Array(memory.buffer, x.furrow_path(), n * 3).slice();
      const w = x.furrow_raster_w(), h = x.furrow_raster_h();
      return {
        path, raster: { w, h, cell: x.furrow_raster_cell(), ox: x.furrow_raster_ox(), oy: x.furrow_raster_oy(),
          mask: new Uint8Array(memory.buffer, x.furrow_mask(), w * h).slice() },
      };
    },
    advance: (s) => x.furrow_advance(s) === 1,
    state: () => new Float64Array(memory.buffer, x.furrow_state(), 32).slice(),
    raster() {
      const w = x.furrow_raster_w(), h = x.furrow_raster_h();
      return new Uint8Array(memory.buffer, x.furrow_raster(), w * h);
    },
    event: (code) => x.furrow_event(code),
    addObstacle: (px, py, r = 0.3, vx = 0, vy = 0) => x.furrow_add_obstacle(px, py, r, vx, vy),
    clearObstacles: () => x.furrow_clear_obstacles(),
    metrics: () => JSON.parse(cstr(x.furrow_metrics_json())),
    // FRWM v1 mission bytes for the kit's /mission endpoint (validated by decoding them back).
    mission(latDeg, lonDeg, h = 0) {
      const n = x.furrow_mission(latDeg, lonDeg, h);
      if (!n) throw new Error(`mission: ${cstr(x.furrow_text()) || "no plan"}`);
      return new Uint8Array(memory.buffer, x.furrow_mission_ptr(), n).slice();
    },
  };
}
