"""Render a simulator run: coverage raster, planned path, true trajectory. Usage:
plot_run.py scenario.json traj.csv path.csv raster.pgm out.png"""
import csv, json, sys
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

sc = json.load(open(sys.argv[1]))
traj = list(csv.DictReader(open(sys.argv[2])))
path = list(csv.DictReader(open(sys.argv[3])))
with open(sys.argv[4], "rb") as f:
    f.readline(); w, h = map(int, f.readline().split()); f.readline()
    img = np.frombuffer(f.read(), dtype=np.uint8).reshape(h, w)
outer = np.array(sc["lawn"]["outer"])
xmin, ymin = outer[:, 0].min() - 1, outer[:, 1].min() - 1
fig, ax = plt.subplots(figsize=(10, 8), dpi=110)
ax.imshow(img, cmap="Greens", extent=(xmin, xmin + w * 0.05, ymin, ymin + h * 0.05), alpha=0.65, vmin=0, vmax=255)
ax.plot(*np.vstack([outer, outer[:1]]).T, color="#222", lw=1.5)
for r in sc.get("noGo", []):
    r = np.array(r); ax.fill(*r.T, color="#c44", alpha=0.35)
for c in sc.get("canopies", []):
    r = np.array(c["ring"]); ax.fill(*r.T, color="#665", alpha=0.18)
for o in sc.get("obstacles", []):
    ax.add_patch(plt.Circle(o["p"], o.get("r", 0.3), color="#a33"))
px = [float(p["x"]) for p in path]; py = [float(p["y"]) for p in path]
ax.plot(px, py, color="#335", lw=0.4, alpha=0.6)
tx = [float(r["x"]) for r in traj]; ty = [float(r["y"]) for r in traj]
ax.plot(tx, ty, color="#d80", lw=0.7)
ax.set_aspect("equal"); ax.set_xlabel("East (m)"); ax.set_ylabel("North (m)")
fig.tight_layout(); fig.savefig(sys.argv[5])
