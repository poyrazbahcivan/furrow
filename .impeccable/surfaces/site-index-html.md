---
version: 1
slug: "site-index-html"
primary_target: "site/index.html"
related_targets: []
---

# Surface: Furrow site homepage (site/index.html)

Mode: Persuade. Audience: recruiters, professors and engineers first; mower-owning builders second; operators and OEMs third (PRODUCT.md). Job: understand in seconds what Furrow is, see it work, and act: get the design files or join the build list. Proof on hand: the real core running in the page (WebAssembly), Monte Carlo summaries, netlists and BOMs, v0 audit. Constraints: no invented customers, prices or field results; simulation labelled as simulation; not affiliated with John Deere; system theme; no serif, no italics, no em dashes.

Decision: unattended (Poyraz delegated design calls; design-language rulebook: pick the best fit and record the reason). The roll ran with challengers (source: api).

Grounded candidates by resonance: 1 land-survey plat (RTK is survey-grade; the lawn as a surveyed parcel), 2 mowing stripes seen from above, 3 machine safety decals (ANSI Z535), 4 engineering drawing sheet with title block, 5 service-manual exploded diagrams, 6 landscape architect planting plan, 7 seed packet and seed catalog. Assigned: 7.

Challenger verdicts (audience identification, product clarity): gravity-rain garden declined (both lose; kept: deterministic replay, every run reproducible from its seed, shown on the page). Drawcord cape declined (kept: one control transforms the whole plane: one Mow button turns the plot into stripes). Algorave floor declined (kept: upcoming change visible before it happens: the planned path is drawn ahead of the mower). Seven-segment display competitive on product clarity only (live values) and declined overall (kept: absence drawn as deliberately as light: unmown cells are drawn, missed area is a visible figure). Ticket wallet declined (kept: nothing disappears, it cancels: a protective stop stamps the run rather than hiding it). Night-market sign river declined.

## Direction contract

THESIS: Furrow is sold the way growers have always sold a crop: as a seed packet. The front says what it is and shows it growing; the back tells you exactly how to sow it, with spacing, depth and days to harvest. The category default it refuses: the dark autonomy-startup hero with a glowing 3D render and a stat row.

OWN-WORLD: Lithographic seed packet. A saturated safety-orange packet field carries whole regions; black process ink for type and rules; a picture window on the packet that holds the live simulator, painted as a printed illustration of a lawn in two flat grass greens with mowing stripes; packet back panels as ruled spec tables ("Sow", "Spacing", "Harvest") and planting diagrams of rows. Type: Archivo Narrow heavy for packet display, Archivo for text, JetBrains Mono only for live values. Dark theme: the same packet printed on black card stock. Stamps: lot number, season, and a printed STOPPED stamp for protective stops. Raises: unmown ground drawn and measured (from seven-segment), the planned path drawn ahead of the machine (from algorave), every demo run replayable from its seed (from gravity-rain garden), stops stamp the run instead of hiding it (from ticket wallet), one Mow control turns the plot into stripes (from drawcord cape).

STORY: The visitor sees a packet named Furrow whose window shows a real lawn being planned and mowed by the real code, understands it is a retrofit kit for the riding mower they already own, believes it because the numbers on the back come from 200 seeded runs, the schematics and the safety design, and acts: opens the design files or joins the build list.

FIRST VIEWPORT: Desktop: one packet front fills the viewport width inside a narrow margin. Top band of the packet: FURROW in Archivo Narrow extra bold at display scale on orange, with the line "Autonomy kit for the riding mower you already own." Below, the picture window (about 60% of the packet height) runs the simulator: lawn, trees, beds, stripes appearing, planned path drawn ahead. Bottom band: three packet facts in a ruled row, and the actions: "Get the design files" (primary pill) and "Join the build list". Phone: packet front stacks band, window (square), facts, actions; actions visible within the first screen.

FORM: Seed packet front and back, candidate 7 of 7, seed:0b40073180eb7bdd.

FINISH: "unreviewed and undocumented is unfinished; this build ends with the finish review, the verdict, DESIGN.md, and every shipping raster carrying its provenance"

## Adaptations after the first build (recorded at fix round)
- Secondary action is "Open the ops console", not "Join the build list": a build list needs a backend or publishing Poyraz's email, both barred until he approves (PRODUCT.md). The ops console is real and demonstrates the product, so it carries the second action.
- Packet facts sit in the side column of the packet front at desktop (beside the window), not a bottom band: this keeps both actions and the facts inside the first 900 px viewport. At phone width they return to a band below the window.
- Packet back (How it works) rebuilt as three ruled panels: Sow (what you fit), Spacing (how it lays the lawn, with a planting diagram), Harvest (what you get), all real values.
