// Screenshot pages at given widths with headless Chromium (Playwright), report console errors and
// horizontal overflow. Usage: node tools/capture.mjs <url> <outdir> [waitMs] [colorScheme]
import { createRequire } from "node:module";
const require = createRequire(process.env.PLAYWRIGHT_PATH ?? "/home/pyro/.local/lib/node_modules/@playwright/cli/node_modules/playwright/index.js");
const { chromium } = require("playwright");
const [url, out, wait = "6000", scheme = "light"] = process.argv.slice(2);
const browser = await chromium.launch({ args: process.env.PW_NO_SANDBOX ? ["--no-sandbox"] : [] });
for (const [w, h, name] of [[1440, 900, "desktop"], [390, 844, "mobile"]]) {
  const page = await browser.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: w < 500 ? 2 : 1, colorScheme: scheme });
  const errors = [];
  page.on("console", (m) => m.type() === "error" && errors.push(m.text()));
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.goto(url, { waitUntil: "networkidle" });
  await page.waitForTimeout(Number(wait));
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  await page.screenshot({ path: `${out}/${name}-${scheme}.png`, fullPage: true });
  await page.screenshot({ path: `${out}/${name}-${scheme}-fold.png` });
  console.log(`${name} ${scheme}: overflow ${overflow}px, console errors ${errors.length}${errors.length ? ": " + errors.join(" | ") : ""}`);
  await page.close();
}
await browser.close();
