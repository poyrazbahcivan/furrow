#!/usr/bin/env python3
"""Loader and estimator benchmark for the Furrow simulation dataset (standard library only).

    python3 data/furrow_data.py                 # benchmark every run in data/sim-backyard
    from furrow_data import load_run; r = load_run("data/sim-backyard/pp-1000")
"""
import csv, gzip, json, math, os, sys

MODES = ["Idle", "Align", "Auto", "Paused", "Done", "Fault"]
SAFETY = ["Init", "Safe", "Armed", "Stopped", "Fault"]
FIELDS = {"t": float, "x": float, "y": float, "psi": float, "ex": float, "ey": float, "epsi": float,
          "v": float, "steer": float, "xte": float, "mode": int, "blades": int, "safety": int, "pause": float, "detour": int}

def load_run(stem):
    """Return {"trajectory": [row dicts], "metrics": {...}} for a run stem like data/sim-backyard/pp-1000."""
    with gzip.open(stem + ".csv.gz", "rt") as f:
        rows = [{k: FIELDS[k](v) for k, v in r.items()} for r in csv.DictReader(f)]
    with open(stem + ".json") as f:
        metrics = json.load(f)
    return {"trajectory": rows, "metrics": metrics}

def wrap(a):
    return (a + math.pi) % (2 * math.pi) - math.pi

def benchmark(rows, est=lambda r: (r["ex"], r["ey"], r["epsi"])):
    """Position and heading error of an estimate against ground truth, over samples in Auto.
    Pass your own `est(row) -> (x, y, psi)` to score another estimator on the same runs."""
    pe, he = [], []
    for r in rows:
        if MODES[r["mode"]] != "Auto":
            continue
        x, y, p = est(r)
        pe.append((x - r["x"]) ** 2 + (y - r["y"]) ** 2)
        he.append(wrap(p - r["psi"]) ** 2)
    n = len(pe)
    return {"samples": n, "pos_rms_m": math.sqrt(sum(pe) / n), "head_rms_rad": math.sqrt(sum(he) / n),
            "pos_max_m": math.sqrt(max(pe))}

def main(folder=os.path.join(os.path.dirname(__file__), "sim-backyard")):
    stems = sorted(p[:-7] for p in os.listdir(folder) if p.endswith(".csv.gz"))
    print(f"{'run':<16}{'samples':>8}{'pos RMS cm':>12}{'head RMS mrad':>15}{'sim RMS cm':>12}")
    for s in stems:
        r = load_run(os.path.join(folder, s))
        b = benchmark(r["trajectory"])
        print(f"{s:<16}{b['samples']:>8}{b['pos_rms_m'] * 100:>12.2f}{b['head_rms_rad'] * 1000:>15.2f}"
              f"{r['metrics']['estimator']['posErrRms_m'] * 100:>12.2f}")

if __name__ == "__main__":
    main(*sys.argv[1:])
