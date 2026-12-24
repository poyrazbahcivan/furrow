// Records the demo film from the running site: the real core mowing, an obstacle drop, an e-stop and
// recovery in the ops console. Usage: node docs/film/record.mjs http://127.0.0.1:8794  (site root served)
import { createRequire } from "node:module";
import { copyFileSync, mkdirSync, readdirSync, rmSync } from "node:fs";
import { join } from "node:path";
const require = createRequire(process.env.PLAYWRIGHT_PATH ?? "/home/pyro/.local/lib/node_modules/@playwright/cli/node_modules/playwright/index.js");
const { chromium } = require("playwright");
const BASE = process.argv[2];
const OUT = "docs/film";
const TMP = join(process.env.TMPDIR ?? "/tmp", "furrow-film");
rmSync(TMP, { recursive: true, force: true }); mkdirSync(TMP, { recursive: true });
const browser = await chromium.launch({ args: process.env.PW_NO_SANDBOX ? ["--no-sandbox"] : [] });

for (const scheme of ["dark", "light"]) {
  const ctx = await browser.newContext({ viewport: { width: 1280, height: 720 }, colorScheme: scheme,
    recordVideo: { dir: TMP, size: { width: 1280, height: 720 } } });
  const p = await ctx.newPage();
  // Scene 1: the console, a full mission at 40x with an obstacle dropped in the path.
  await p.goto(`${BASE}/ops/`, { waitUntil: "networkidle" });
  await p.waitForTimeout(1500);
  await p.click("#t-speed");                                      // 10x -> 40x
  const box = await p.locator("#map").boundingBox();
  // Two obstacles on future passes, dropped before the start so the radar finds them ahead.
  for (const [fx, fy] of [[0.40, 0.70], [0.80, 0.62]]) {
    await p.mouse.click(box.x + box.width * fx, box.y + box.height * fy);
    await p.waitForTimeout(500);
  }
  await p.click("#c-start");
  await p.waitForTimeout(16000);
  // Scene 2: e-stop, the named cause, re-arm.
  await p.click("#r-estop");
  await p.waitForTimeout(3000);
  await p.click("#r-arm");
  await p.waitForTimeout(9000);
  await ctx.close();
  const vid = await p.video().path();
  copyFileSync(vid, join(OUT, `furrow-console-${scheme}.webm`));
}
await browser.close();
console.log("film written");
