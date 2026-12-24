// Prints the datasheet, poster and deck to docs/pdf/ and writes page previews for review.
// Serve the repository root first:  python3 -m http.server -d . 8794 --bind 127.0.0.1
//   node docs/print/print.mjs http://127.0.0.1:8794 [only]
import { createRequire } from "node:module";
const require = createRequire("/home/pyro/.local/lib/node_modules/@playwright/cli/node_modules/playwright/index.js");
const { chromium } = require("playwright");
const base = process.argv[2] || "http://127.0.0.1:8794";
const only = process.argv[3];
const DOCS = [
  { name: "datasheet", pdf: { format: "Letter" }, view: { width: 816, height: 1056 } },
  { name: "poster", pdf: { width: "36in", height: "48in" }, view: { width: 1728, height: 2304 } },
  { name: "deck", pdf: { width: "13.333in", height: "7.5in" }, view: { width: 1280, height: 720 } },
];
const b = await chromium.launch({ args: ["--no-sandbox"] });
for (const d of DOCS) {
  if (only && d.name !== only) continue;
  const p = await b.newPage({ viewport: d.view, colorScheme: "light" });
  const errs = [];
  p.on("console", (m) => m.type() === "error" && errs.push(m.text()));
  p.on("requestfailed", (r) => errs.push(`failed ${r.url()}`));
  await p.goto(`${base}/docs/print/${d.name}.html`, { waitUntil: "networkidle" });
  await p.evaluate(() => document.fonts.ready);
  const overflow = await p.evaluate(() => [...document.querySelectorAll(".page, .slide, .poster")].map((el, i) => (el.scrollHeight > el.clientHeight + 1 || el.scrollWidth > el.clientWidth + 1) ? i + 1 : 0).filter(Boolean));
  await p.pdf({ path: `docs/pdf/${d.name}.pdf`, printBackground: true, preferCSSPageSize: true, ...d.pdf });
  await p.screenshot({ path: `${process.env.TMPDIR || "/tmp"}/print-${d.name}.png`, fullPage: true });
  console.log(d.name, "overflowing pages:", overflow.length ? overflow.join(",") : "none", "errors:", errs.length, errs.slice(0, 3).join(" | "));
  await p.close();
}
await b.close();
