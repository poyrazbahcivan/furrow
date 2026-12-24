// Drive the ops console through its main states and capture each at desktop and phone width.
import { createRequire } from "node:module";
const require = createRequire("/home/pyro/.local/lib/node_modules/@playwright/cli/node_modules/playwright/index.js");
const { chromium } = require("playwright");
const [url, out, scheme = "light"] = process.argv.slice(2);
const browser = await chromium.launch({ args: process.env.PW_NO_SANDBOX ? ["--no-sandbox"] : [] });
for (const [w, h, name] of [[1440, 900, "desktop"], [390, 844, "mobile"]]) {
  const page = await browser.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: w < 500 ? 2 : 1, colorScheme: scheme });
  const errors = [];
  page.on("console", (m) => m.type() === "error" && errors.push(m.text()));
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.goto(url, { waitUntil: "networkidle" });
  await page.waitForTimeout(800);
  await page.click("#c-start");
  await page.waitForTimeout(7000);
  await page.screenshot({ path: `${out}/ops-${name}-${scheme}-mowing.png`, fullPage: true });
  await page.click("#r-estop");
  await page.waitForTimeout(1500);
  await page.screenshot({ path: `${out}/ops-${name}-${scheme}-stopped.png`, fullPage: true });
  const overflow = await page.evaluate(() => document.documentElement.scrollWidth - window.innerWidth);
  await page.click("#r-arm");
  await page.waitForTimeout(1500);
  const word = await page.textContent("#state-word");
  console.log(`${name} ${scheme}: overflow ${overflow}px, after re-arm "${word}", console errors ${errors.length}${errors.length ? ": " + errors.join(" | ") : ""}`);
  await page.close();
}
await browser.close();
