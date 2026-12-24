// Builds README images from the locally served repository (serve the repo root, not site/):
//   python3 -m http.server -d . 8794 --bind 127.0.0.1 &
//   node docs/brand/build_brand.mjs http://127.0.0.1:8794
//   python3 docs/brand/make_gif.py
// Outputs to docs/img: banner and social card (light, dark), homepage and console screenshots,
// and docs/brand/frames for the demo GIF. Only Furrow's own pages are captured.
import { createRequire } from "node:module";
import { mkdirSync, rmSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
const require = createRequire(process.env.PLAYWRIGHT_PATH ?? "/home/pyro/.local/lib/node_modules/@playwright/cli/node_modules/playwright/index.js");
const { chromium } = require("playwright");

const HERE = dirname(fileURLToPath(import.meta.url));
const OUT = join(HERE, "..", "img");
const FRAMES = join(HERE, "frames");
const BASE = process.argv[2] || "http://127.0.0.1:8794";
rmSync(FRAMES, { recursive: true, force: true });
mkdirSync(FRAMES, { recursive: true });
mkdirSync(OUT, { recursive: true });
const browser = await chromium.launch({ args: process.env.PW_NO_SANDBOX ? ["--no-sandbox"] : [] });

if (!process.env.ONLY_CARDS)
// 1. Demo frames: the packet window while the real core mows the backyard at 40x, start to finish.
{
  const p = await browser.newPage({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 2, colorScheme: "light" });
  await p.goto(`${BASE}/site/`, { waitUntil: "networkidle" });
  await p.evaluate(() => document.fonts.ready);
  const win = p.locator(".instrument");
  let i = 0, done = false;
  // About 30 evenly spaced frames over the run (about 29 s at 40x).
  for (; i < 80 && !done; i++) {
    await win.screenshot({ path: join(FRAMES, `f${String(i).padStart(3, "0")}-${i === 0 ? 12 : 10}.png`) });
    done = await p.evaluate(() => document.getElementById("r-mode")?.textContent === "Done");
    await p.waitForTimeout(700);
  }
  await win.screenshot({ path: join(FRAMES, `f${String(i).padStart(3, "0")}-40.png`) });
  await p.locator("#field").screenshot({ path: join(OUT, "window-final-light.png") });
  await p.emulateMedia({ colorScheme: "dark" });
  await p.waitForTimeout(300);
  await p.locator("#field").screenshot({ path: join(OUT, "window-final-dark.png") });
  await p.close();
}

// 2. Screenshots: homepage first screen and the ops console, both themes, at 2x.
if (!process.env.ONLY_CARDS) for (const scheme of ["light", "dark"]) {
  const p = await browser.newPage({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 2, colorScheme: scheme });
  await p.goto(`${BASE}/site/`, { waitUntil: "networkidle" });
  await p.waitForTimeout(15000);
  await p.screenshot({ path: join(OUT, `home-${scheme}.png`) });
  await p.goto(`${BASE}/site/ops/`, { waitUntil: "networkidle" });
  await p.click("#c-start");
  await p.click("#t-speed"); await p.click("#t-speed");   // 40x
  await p.waitForTimeout(12000);
  await p.screenshot({ path: join(OUT, `ops-${scheme}.png`) });
  await p.close();
}

// 3. Banner (1280x400) and social preview (1280x640), rendered from banner.html.
for (const [kind, w, h] of [["banner", 1280, 400], ["social", 1280, 640]]) {
  for (const scheme of ["light", "dark"]) {
    const p = await browser.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: kind === "banner" ? 2 : 1 });
    await p.goto(`${BASE}/docs/brand/banner.html?scheme=${scheme}&kind=${kind}`, { waitUntil: "networkidle" });
    await p.evaluate(() => document.fonts.ready);
    await p.screenshot({ path: join(OUT, `${kind}-${scheme}.png`) });
    await p.close();
  }
}
await browser.close();
console.log("brand images written to docs/img");
