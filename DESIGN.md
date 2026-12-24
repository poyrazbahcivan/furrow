---
version: alpha
name: Furrow
description: Open, safety-first autonomy retrofit for the riding mower you already own, presented as a mission control instrument.
colors:
  primary: "#0a7396"
  on-primary: "#ffffff"
  primary-soft: "#e2f3f8"
  instrument-bg: "#f3f4f6"
  surface: "#ffffff"
  raise: "#eaedf1"
  ink: "#0c0f13"
  muted: "#4b5563"
  line: "#d6dae0"
  line-strong: "#aab1bb"
  status-ok: "#157a3c"
  status-ok-soft: "#e3f3e8"
  status-warn: "#8a5800"
  status-warn-soft: "#fbf0d9"
  status-stop: "#b8232a"
  status-stop-soft: "#fbe5e6"
  estop: "#c8252c"
  estop-ink: "#ffffff"
  map-bg: "#eef1f4"
  map-ink: "#3b4450"
  map-lawn: "#a3b89d"
  map-cut: "#cad6c6"
  map-stripe-a: "#d9e2d6"
  map-stripe-b: "#b8c8b3"
  map-bed: "#c8beb3"
  map-crown: "#879f80"
  map-trunk: "#5a4636"
  primary-dark: "#3fd2f5"
  on-primary-dark: "#03141a"
  primary-soft-dark: "#0c2630"
  instrument-bg-dark: "#0a0c0f"
  surface-dark: "#101318"
  raise-dark: "#171b22"
  ink-dark: "#e7ebf0"
  muted-dark: "#9ba4b1"
  line-dark: "#232933"
  line-strong-dark: "#3a424e"
  status-ok-dark: "#4ad386"
  status-ok-soft-dark: "#0f2618"
  status-warn-dark: "#f2ae45"
  status-warn-soft-dark: "#2b1f0a"
  status-stop-dark: "#ff6b70"
  status-stop-soft-dark: "#2e1113"
  map-bg-dark: "#0d1014"
  map-ink-dark: "#8b96a4"
  map-lawn-dark: "#16231b"
  map-cut-dark: "#2a4532"
  map-stripe-a-dark: "#3a6045"
  map-stripe-b-dark: "#2c4c37"
  map-bed-dark: "#3b2f27"
  map-crown-dark: "#0e1812"
  map-trunk-dark: "#6d5642"
typography:
  display:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "3.5rem"
    fontWeight: 600
    lineHeight: 1.05
    letterSpacing: "-0.025em"
  headline:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "2.125rem"
    fontWeight: 600
    lineHeight: 1.15
    letterSpacing: "-0.02em"
  state-word:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "1.75rem"
    fontWeight: 600
    lineHeight: 1.1
    letterSpacing: "-0.015em"
  title:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "1.0625rem"
    fontWeight: 600
    lineHeight: 1.3
  lede:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "1.1875rem"
    fontWeight: 400
    lineHeight: 1.5
  body:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "1rem"
    fontWeight: 400
    lineHeight: 1.55
  label:
    fontFamily: "IBM Plex Sans, system-ui, -apple-system, Segoe UI, sans-serif"
    fontSize: "0.75rem"
    fontWeight: 400
    lineHeight: 1.4
  data:
    fontFamily: "IBM Plex Mono, ui-monospace, SFMono-Regular, monospace"
    fontSize: "0.9375rem"
    fontWeight: 500
    lineHeight: 1.4
    fontFeature: "tnum"
rounded:
  s: "6px"
  m: "8px"
spacing:
  xs: "8px"
  s: "16px"
  m: "32px"
  l: "48px"
  xl: "72px"
components:
  button-primary:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.on-primary}"
    typography: "{typography.body}"
    rounded: "{rounded.s}"
    padding: "0.65rem 1.1rem"
    height: "44px"
  button-primary-dark:
    backgroundColor: "{colors.primary-dark}"
    textColor: "{colors.on-primary-dark}"
    rounded: "{rounded.s}"
  button-secondary:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    rounded: "{rounded.s}"
    padding: "0.65rem 1.1rem"
    height: "44px"
  button-estop:
    backgroundColor: "{colors.estop}"
    textColor: "{colors.estop-ink}"
    rounded: "{rounded.s}"
    padding: "0.6rem 1rem"
    height: "44px"
  control-pressed:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.surface}"
    rounded: "{rounded.s}"
    height: "36px"
  instrument-panel:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    rounded: "{rounded.m}"
  telemetry-cell:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    typography: "{typography.data}"
    padding: "0.55rem 0.9rem"
  state-ok:
    backgroundColor: "{colors.status-ok-soft}"
    textColor: "{colors.status-ok}"
    typography: "{typography.state-word}"
    rounded: "{rounded.m}"
    padding: "0.85rem 1rem"
  state-warn:
    backgroundColor: "{colors.status-warn-soft}"
    textColor: "{colors.status-warn}"
    rounded: "{rounded.m}"
  state-stop:
    backgroundColor: "{colors.status-stop-soft}"
    textColor: "{colors.status-stop}"
    rounded: "{rounded.m}"
  state-ok-dark:
    backgroundColor: "{colors.status-ok-soft-dark}"
    textColor: "{colors.status-ok-dark}"
    rounded: "{rounded.m}"
  state-warn-dark:
    backgroundColor: "{colors.status-warn-soft-dark}"
    textColor: "{colors.status-warn-dark}"
    rounded: "{rounded.m}"
  state-stop-dark:
    backgroundColor: "{colors.status-stop-soft-dark}"
    textColor: "{colors.status-stop-dark}"
    rounded: "{rounded.m}"
  stop-flag:
    backgroundColor: "{colors.estop}"
    textColor: "{colors.estop-ink}"
    rounded: "{rounded.s}"
    padding: "0.45rem 0.85rem"
  card:
    backgroundColor: "{colors.surface}"
    textColor: "{colors.ink}"
    rounded: "{rounded.m}"
    padding: "20px"
  card-dark:
    backgroundColor: "{colors.surface-dark}"
    textColor: "{colors.ink-dark}"
    rounded: "{rounded.m}"
    padding: "20px"
  map-hint:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.surface}"
    rounded: "{rounded.s}"
    padding: "0.45rem 0.75rem"
---

# Design System: Furrow

## Overview

**Creative North Star: "Mission control"**

Furrow is presented the way serious robotics companies present their machines: as an instrument, not a poster. Graphite and instrument-white surfaces, 1px hairline rules, small radii and one cool signal accent carry everything. The live simulator is a telemetry panel showing real values from the real C++ core, and every claim on the page is a measured number with its method beside it.

The owner picked this world on 2026-12-24 from three directions (mission control, engineering datasheet, research lab) after rejecting the previous "seed-packet" world, with its safety orange and packet metaphor, as childish. He asked for something professional and techy. That reason governs every choice here: when a device would read as playful, decorative or marketing-loud, it is out.

The ops console inherits the same tokens at full operating density. It answers one question first, in words: what is the machine doing and why. The map in both surfaces is a top-down survey map with a 5m grid, scale bar and north mark, drawn on canvas from the same custom properties.

**Key Characteristics:**
- Graphite (dark) and instrument white (light) surfaces, following the device theme by default.
- One accent, cyan, reserved for the primary action, the plan line, the selected source and links.
- Hairline 1px rules and borders do the structural work; no shadows for depth.
- IBM Plex Sans for words; IBM Plex Mono only for live values and data.
- Status colours (green, amber, red) always paired with a word.
- The e-stop is the same red with white text in both themes.

## Colors

A near-neutral instrument palette with one cyan signal, three status hues and a muted survey-map set; every value has a light and a dark twin.

### Primary
- **Signal Cyan** (#0a7396 light, #3fd2f5 dark): the only accent. Primary buttons, the selected source segment, the planned path on the map, text links, focus rings, the software switch in the stop chain diagram. Text on it is white in light (5.4:1) and near-black #03141a in dark.
- **Cyan Wash** (#e2f3f8 light, #0c2630 dark): the fill behind the accented stop chain box only.

### Neutral
- **Instrument Background** (#f3f4f6 light, #0a0c0f dark): the page.
- **Surface** (#ffffff light, #101318 dark): panels, cards, tables, the top bar of the console, the ops rail.
- **Raise** (#eaedf1 light, #171b22 dark): table heads, the idle state block, hardware boxes in diagrams, pressed button background.
- **Ink** (#0c0f13 light, #e7ebf0 dark): text and wires. Also the fill of pressed toggles and of the map hint.
- **Muted** (#4b5563 light, #9ba4b1 dark): secondary text, labels, captions.
- **Line** (#d6dae0 light, #232933 dark) and **Line Strong** (#aab1bb light, #3a424e dark): hairline rules and borders; strong lines frame controls.

### Status
- **OK Green** (#157a3c / #4ad386), **Warn Amber** (#8a5800 / #f2ae45), **Stop Red** (#b8232a / #ff6b70), each with a soft fill (#e3f3e8 / #0f2618, #fbf0d9 / #2b1f0a, #fbe5e6 / #2e1113) for the console state block and the 3px ring around status dots.
- **E-stop Red** (#c8252c, both themes): the e-stop control and the protective stop flag. Always white text.

### Survey map
- Light: ground #eef1f4, grid ink at 7% opacity, labels #3b4450, lawn to mow #a3b89d, cut #cad6c6, stripes #d9e2d6 and #b8c8b3, beds #c8beb3, tree crowns #879f80, trunks #5a4636, mower #0c0f13.
- Dark: ground #0d1014, grid at 5%, labels #8b96a4, lawn #16231b, cut #2a4532, stripes #3a6045 and #2c4c37, beds #3b2f27, crowns #0e1812, trunks #6d5642, mower #e7ebf0.
- The plan line is Signal Cyan; dropped obstacles are Warn Amber squares. The canvas reads every colour from the custom properties at draw time, so the map follows the theme.

### Named Rules
**The One Signal Rule.** Cyan is the only accent. If a second hue appears that is not a status colour or a map colour, it is a defect.

**The Words With Colour Rule.** A status colour never stands alone: every dot, state block and event row carries a word (Mowing, Paused, Protective stop, Link lost).

**The Same Red Rule.** The e-stop is #c8252c with white text in light and dark alike, because the control must look identical to the physical button whatever the theme.

**The System Theme Rule.** The page follows prefers-color-scheme. A manual choice (Theme: system, light, dark toggle) is stored as furrow-theme and applied as data-theme only after the visitor presses the toggle.

## Typography

**Word font:** IBM Plex Sans (system-ui, -apple-system, Segoe UI fallbacks), self-hosted variable 100 to 700. Engineered, neutral, legible in sunlight.
**Data font:** IBM Plex Mono (ui-monospace fallback) at 400, 500 and 600 with tabular numerals, used only for live values, measurements in tables, map labels, timestamps and input fields that take addresses or coordinates.

### Hierarchy
- **Display** (600, fluid from 2.25rem to 3.5rem, line-height 1.05, -0.025em): the homepage headline only.
- **Headline** (600, fluid from 1.625rem to 2.125rem, 1.15, -0.02em): section titles.
- **State word** (600, 1.75rem, 1.1, -0.015em): the console's one-word machine state.
- **Title** (600, 1rem to 1.0625rem): card and panel titles.
- **Lede** (400, 1.125rem to 1.1875rem, 1.5, muted, 40 to 58ch): the paragraph under a headline.
- **Body** (400, 1rem, 1.55): running text, 0.9375rem in tables and cards.
- **Label** (400, 0.75rem to 0.8125rem, muted): telemetry names, captions, table heads, the key.
- **Data** (Plex Mono 500, 0.9375rem to 1rem, tabular): telemetry values and numeric cells.

### Named Rules
**The Mono Means Live Rule.** Plex Mono marks a value the machine produced or a measured number. Headings, labels and prose are always Plex Sans.

**The Upright Rule.** No serif faces and no italics anywhere, in either surface.

## Layout

- Container: min(1240px, 100% minus 48px), 32px gutters below 760px.
- Homepage hero: a 5fr / 8fr grid with 48px column gap, copy and spec list left, the instrument panel right; collapses to one column below 1080px (copy, instrument, spec list).
- Section rhythm: 72px vertical padding (56px on phones), each section opened by a hairline rule; the section head reuses the 5fr / 8fr split for title and lede.
- Card grids: three panels and four repository cards with 16px gaps, collapsing to one column on phones.
- Ops console: a 320 to 380px rail beside the map, full viewport height; below 860px the rail dissolves and the order becomes state, map (4:3), controls, then remote, values and events.
- Spacing steps in use: 8, 16, 20 (card padding), 32, 48, 72px.
- Breakpoints: 1080px, 860px (console), 760px, 420px (console).
- Touch targets: 44px minimum for actions; 36px for compact tools and toggles on desktop, raised to 44px on phones.

## Elevation & Depth

Flat. Depth comes from tonal layering (background, surface, raise) and 1px hairlines, never from shadows.

**Shadow Vocabulary:**
- `0 0 0 3px var(--ok-soft | --warn-soft | --stop-soft)`: a solid, unblurred ring around 8px status dots. It is a halo for legibility, not a glow.
- No other box-shadow exists. The dialog backdrop is a flat dim (rgb 5 7 10 at 60%).

### Named Rules
**The Hairline Rule.** Structure is drawn with 1px lines (line or line-strong). If something needs to stand out, change its tone or border, not its elevation.

## Shapes

- Panels, cards, tables, the state block and dialogs: 8px radius.
- Buttons, controls, inputs, the stop flag, the map hint and the theme toggle: 6px radius.
- Segmented control inner buttons and focus rings: 4px.
- Status dots: circles. Map key swatches: 2px.
- The favicon and brand mark are three rounded bars of decreasing length (a lawn being cut in passes), the last one in cyan.

## Components

### Buttons
Quiet, rectangular, decisive. 44px tall, 6px radius, Plex Sans 500 at 0.9375rem.
- **Primary:** cyan fill and border, white text (near-black in dark), weight 600; hover mixes 14% ink into the cyan. One per view.
- **Secondary:** surface fill, line-strong border, ink text; hover darkens the border to ink; active fills raise; disabled drops to muted text on a line border.
- **E-stop:** #c8252c fill, white 600 text; hover and active use brightness 0.92. On the simulated remote it spans the row at 52px.
- **Compact control / tool** (36px, 0.875rem): same anatomy; the pressed state inverts to an ink fill with surface text.

### Instrument panel (signature)
The homepage simulator: surface panel with an 8px radius and hairline border. A head row (title, mono source and seed, status word with dot), a 16:10 survey map canvas, a six-value telemetry strip, and a footer of controls with a muted note. On a protective stop a red flag (e-stop red, white text) drops at the top centre of the map with the named cause.

### Telemetry strip
Six cells (Cut, Elapsed, Fix, Position sigma, Off path, Speed) divided by hairlines; muted 0.75rem label over a Plex Mono 500 value. Three columns by two rows on phones.

### State block (console signature)
The console's first read: the state word in 1.75rem 600 over a muted reason line, in a raise box with a line-strong border when idle, and in the soft status fill with the status colour as border and word when OK, warn or stop.

### Live values grid and event timeline
Two-column definition grid with hairline dividers in an 8px frame. The timeline lists mono timestamps against event text; warn and stop rows colour their text and set it to 600.

### Source segmented control
A line-strong framed pill of two buttons (Simulator, Mower); the checked one takes the cyan fill.

### Cards and data tables
Surface, hairline border, 8px radius, 20px padding. Tables use hairline row rules, raise-filled heads in muted 0.8125rem, numeric cells in Plex Mono, right-aligned.

### Diagrams
Inline SVG with the same tokens: boxes on surface with line-strong strokes, hardware boxes on raise, the software-gated switch in Cyan Wash with a cyan stroke, ink wires, dashed muted feedback lines. On phones the stop chain diagram becomes a stacked list.

### Dialogs and inputs
8px radius surface dialog with a line-strong border; labels 500 at 0.875rem; inputs on the page background in Plex Mono, 44px, 6px radius, cyan border on focus, stop red when invalid.

## Do's and Don'ts

### Do:
- **Do** keep cyan (#0a7396 light, #3fd2f5 dark) as the single accent for the primary action, the plan line, the selected source and links.
- **Do** pair every status colour with a word.
- **Do** render the e-stop and stop flag in #c8252c with white text in both themes.
- **Do** follow prefers-color-scheme by default and let the manual toggle override only after it is pressed.
- **Do** set words in IBM Plex Sans and live values and measured data in IBM Plex Mono with tabular numerals.
- **Do** build structure from 1px hairlines and tonal layers, with 8px radii on containers and 6px on controls.
- **Do** state a method or source next to every number.

### Don't:
- **Don't** use serif faces or italics.
- **Don't** add a second accent colour or reuse status colours as decoration.
- **Don't** use eyebrows or kicker labels above headings.
- **Don't** use gradients, glows, glassmorphism, backdrop blur or drop shadows.
- **Don't** set headings, labels or prose in Plex Mono.
- **Don't** put white text on the dark-theme cyan or change the e-stop red per theme.
- **Don't** bring back the seed-packet world's orange, stamps, tilted forms or packet metaphor.

### Tell budget
- **The six-value telemetry strip** is a data instrument, not a stat row: it shows live values from the running simulator, changes every frame and has no marketing figures in it. It stays.
- **The 3px soft ring around status dots** is a solid, unblurred halo that keeps an 8px dot legible on both surfaces; it is not a glow and must not gain blur.
- **The two-tone stripe swatch** in the map key uses a hard 50% stop to show two stripe colours side by side; it is a swatch, not a gradient.
