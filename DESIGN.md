---
version: alpha
name: Furrow
description: Open, safety-first autonomy retrofit for the riding mower you already own, sold the way growers sell a crop, as a lithographic seed packet.
colors:
  primary: "#ff5f00"
  packet-hover: "#e65500"
  on-packet: "#141414"
  ink: "#141414"
  ink-press: "#000000"
  stock: "#f7f7f5"
  panel: "#ecece8"
  muted: "#3d3d3a"
  muted-console: "#45443f"
  line: "#c9c8c2"
  paper-white: "#ffffff"
  stamp-red: "#c21d12"
  lawn-ground: "#e9e4d6"
  lawn-grass: "#4c7431"
  lawn-cut: "#86b75a"
  lawn-stripe-a: "#a3d072"
  lawn-stripe-b: "#6f9f45"
  lawn-crown: "#3d6128"
  diagram-field: "#5f8f3c"
  diagram-pass: "#8fbf62"
  diagram-headland: "#6f9f46"
  state-ok: "#1d6b34"
  state-ok-bg: "#dcefdc"
  state-warn: "#7a4a00"
  state-warn-bg: "#ffe7bf"
  state-stop: "#b3160c"
  state-stop-bg: "#ffdcd6"
  ink-dark: "#f1efea"
  stock-dark: "#141311"
  panel-dark: "#1f1d1a"
  muted-dark: "#c9c6bf"
  muted-console-dark: "#c4c1ba"
  line-dark: "#3a3833"
  state-ok-dark: "#8fd6a0"
  state-ok-bg-dark: "#16301d"
  state-warn-dark: "#ffc56b"
  state-warn-bg-dark: "#3a2a0c"
  state-stop-dark: "#ff8a7d"
  state-stop-bg-dark: "#3d1410"
typography:
  display:
    fontFamily: "Archivo Narrow, Archivo, system-ui, sans-serif"
    fontSize: "8rem"
    fontWeight: 700
    lineHeight: 0.8
    letterSpacing: "-0.02em"
  headline:
    fontFamily: "Archivo Narrow, Archivo, system-ui, sans-serif"
    fontSize: "3.5rem"
    fontWeight: 700
    lineHeight: 1
    letterSpacing: "-0.005em"
  title:
    fontFamily: "Archivo Narrow, Archivo, system-ui, sans-serif"
    fontSize: "1.75rem"
    fontWeight: 700
    lineHeight: 1.05
  packet-line:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "1.75rem"
    fontWeight: 650
    lineHeight: 1.12
    letterSpacing: "-0.012em"
  lede:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "1.3125rem"
    fontWeight: 400
    lineHeight: 1.45
  body:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "1.0625rem"
    fontWeight: 400
    lineHeight: 1.55
  label:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "0.875rem"
    fontWeight: 600
    lineHeight: 1.35
  button:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "1rem"
    fontWeight: 700
    lineHeight: 1
  console-state:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "2rem"
    fontWeight: 800
    lineHeight: 1.05
    letterSpacing: "-0.01em"
  console-body:
    fontFamily: "Archivo, system-ui, sans-serif"
    fontSize: "1rem"
    fontWeight: 400
    lineHeight: 1.45
  data:
    fontFamily: "JetBrains Mono, ui-monospace, monospace"
    fontSize: "0.8125rem"
    fontWeight: 500
    lineHeight: 1.4
    fontFeature: "\"tnum\""
rounded:
  key: "3px"
  tag: "6px"
  field: "8px"
  window: "10px"
  packet: "14px"
  pill: "999px"
spacing:
  space-1: "0.5rem"
  space-2: "1rem"
  space-3: "1.5rem"
  space-4: "2.5rem"
  space-5: "4rem"
  space-6: "7rem"
components:
  button-primary:
    backgroundColor: "{colors.on-packet}"
    textColor: "{colors.primary}"
    typography: "{typography.button}"
    rounded: "{rounded.pill}"
    padding: "0.7rem 1.35rem"
    height: "48px"
  button-primary-hover:
    backgroundColor: "{colors.ink-press}"
    textColor: "{colors.primary}"
  button-ghost:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.on-packet}"
    typography: "{typography.button}"
    rounded: "{rounded.pill}"
    padding: "0.7rem 1.35rem"
    height: "48px"
  chip:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.on-packet}"
    typography: "{typography.label}"
    rounded: "{rounded.pill}"
    padding: "0.45rem 0.95rem"
    height: "40px"
  chip-pressed:
    backgroundColor: "{colors.on-packet}"
    textColor: "{colors.primary}"
  chip-stop:
    backgroundColor: "{colors.stamp-red}"
    textColor: "{colors.paper-white}"
    rounded: "{rounded.pill}"
    height: "40px"
  readout-tag:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.stock}"
    typography: "{typography.data}"
    rounded: "{rounded.tag}"
    padding: "0.2rem 0.5rem"
  stopped-stamp:
    backgroundColor: "{colors.stock}"
    textColor: "{colors.stamp-red}"
    typography: "{typography.headline}"
    rounded: "{rounded.window}"
  console-button:
    backgroundColor: "{colors.stock}"
    textColor: "{colors.ink}"
    typography: "{typography.button}"
    rounded: "{rounded.pill}"
    padding: "0.65rem 1.1rem"
    height: "48px"
  console-button-primary:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.on-packet}"
    typography: "{typography.button}"
    rounded: "{rounded.pill}"
    padding: "0.65rem 1.1rem"
    height: "48px"
  console-button-primary-hover:
    backgroundColor: "{colors.packet-hover}"
    textColor: "{colors.on-packet}"
  console-button-stop:
    backgroundColor: "{colors.stamp-red}"
    textColor: "{colors.paper-white}"
    typography: "{typography.button}"
    rounded: "{rounded.pill}"
    height: "56px"
  source-selected:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.on-packet}"
    rounded: "{rounded.pill}"
    padding: "0.55rem 0.95rem"
    height: "40px"
  tool-pressed:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.stock}"
    rounded: "{rounded.pill}"
    padding: "0.45rem 0.9rem"
    height: "40px"
  state-idle:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.ink}"
    typography: "{typography.console-state}"
    rounded: "{rounded.window}"
    padding: "0.9rem 1rem"
  state-ok:
    backgroundColor: "{colors.state-ok-bg}"
    textColor: "{colors.state-ok}"
    typography: "{typography.console-state}"
    rounded: "{rounded.window}"
  state-warn:
    backgroundColor: "{colors.state-warn-bg}"
    textColor: "{colors.state-warn}"
    typography: "{typography.console-state}"
    rounded: "{rounded.window}"
  state-stop:
    backgroundColor: "{colors.state-stop-bg}"
    textColor: "{colors.state-stop}"
    typography: "{typography.console-state}"
    rounded: "{rounded.window}"
  state-ok-dark:
    backgroundColor: "{colors.state-ok-bg-dark}"
    textColor: "{colors.state-ok-dark}"
  state-warn-dark:
    backgroundColor: "{colors.state-warn-bg-dark}"
    textColor: "{colors.state-warn-dark}"
  state-stop-dark:
    backgroundColor: "{colors.state-stop-bg-dark}"
    textColor: "{colors.state-stop-dark}"
  map-hint:
    backgroundColor: "{colors.ink}"
    textColor: "{colors.stock}"
    typography: "{typography.label}"
    rounded: "{rounded.field}"
    padding: "0.45rem 0.75rem"
  input:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.ink}"
    typography: "{typography.data}"
    rounded: "{rounded.field}"
    padding: "0.65rem 0.75rem"
    height: "44px"
  page:
    backgroundColor: "{colors.stock}"
    textColor: "{colors.ink}"
    typography: "{typography.body}"
  page-muted:
    backgroundColor: "{colors.stock}"
    textColor: "{colors.muted}"
    typography: "{typography.body}"
  console-panel:
    backgroundColor: "{colors.panel}"
    textColor: "{colors.muted-console}"
    typography: "{typography.console-body}"
  hairline-rule:
    backgroundColor: "{colors.line}"
    height: "1px"
  page-dark:
    backgroundColor: "{colors.stock-dark}"
    textColor: "{colors.ink-dark}"
    typography: "{typography.body}"
  page-muted-dark:
    backgroundColor: "{colors.stock-dark}"
    textColor: "{colors.muted-dark}"
    typography: "{typography.body}"
  console-panel-dark:
    backgroundColor: "{colors.panel-dark}"
    textColor: "{colors.muted-console-dark}"
    typography: "{typography.console-body}"
  hairline-rule-dark:
    backgroundColor: "{colors.line-dark}"
    height: "1px"
  picture-window:
    backgroundColor: "{colors.lawn-ground}"
    rounded: "{rounded.window}"
  key-to-mow:
    backgroundColor: "{colors.lawn-grass}"
    rounded: "{rounded.key}"
    size: "0.9rem"
  key-cut:
    backgroundColor: "{colors.lawn-cut}"
    rounded: "{rounded.key}"
    size: "0.9rem"
  key-stripe-light:
    backgroundColor: "{colors.lawn-stripe-a}"
    rounded: "{rounded.key}"
    size: "0.9rem"
  key-stripe-dark:
    backgroundColor: "{colors.lawn-stripe-b}"
    rounded: "{rounded.key}"
    size: "0.9rem"
  key-tree:
    backgroundColor: "{colors.lawn-crown}"
    rounded: "{rounded.pill}"
    size: "0.9rem"
  planting-field:
    backgroundColor: "{colors.diagram-field}"
    rounded: "{rounded.field}"
  planting-headland:
    backgroundColor: "{colors.diagram-headland}"
  planting-pass:
    backgroundColor: "{colors.diagram-pass}"
---

# Design System: Furrow

## Overview

**Creative North Star: "The Seed Packet"**

Furrow is sold the way growers have always sold a crop: as a seed packet. The front says what it is and shows it growing; the back tells you exactly how to sow it, with spacing, depth and days to harvest. A saturated safety-orange packet field carries whole regions, process black prints the type and the rules, and a picture window on the packet holds the live simulator, painted as a flat printed illustration of a lawn in two grass greens with mowing stripes. Packet back panels are ruled spec tables (Sow, Spacing, Harvest) and planting diagrams of rows. The dark theme is the same packet printed on black card stock. The category default this refuses is the dark autonomy-startup hero with a glowing 3D render and a stat row.

The world was chosen unattended. Poyraz delegated every design call for this build ("you know best, you decide"), so the direction roll (seed:0b40073180eb7bdd) dealt candidate 7 of 7, the seed packet, and it was kept over six challengers because it does the two jobs the audience judges on at once: it makes the product read in seconds (a named packet whose window shows a real lawn being planned and mowed by the real code) and it gives every number a natural home (the packet back, where growers have always printed spacing and days to harvest). Ideas kept from declined challengers: every demo run replayable from its seed, one Mow control that turns the plot into stripes, the planned path drawn ahead of the machine, unmown ground drawn and measured, and a protective stop that stamps the run instead of hiding it.

The ops console inherits the world, set restrained. Its structure came from its own roll (seed:49440b38326b923a): candidate 7 of 7, a phone-first status stack that widens to a 400 px left rail beside the map, with the event log kept from candidate 5 as the run's timeline. The console answers one question first, in words: what is the machine doing and why. It refuses the dashboard default of a map wall with tiny status chips.

**Key Characteristics:**
- One accent, packet orange, used as a whole field on the site and as the single primary action on the console.
- Black process ink: 2 px and 3 px rules, ruled tables, no boxes where a rule will do.
- A printed picture window holds the live simulator; it is part of the packet, not a card.
- Condensed uppercase packet display over a plain grotesque text face; mono only for live values.
- Flat print: no shadows, no glows, no gradients, no glass.
- System theme by default; light and dark are the same packet on white and black stock.

## Colors

A printed two-ink palette: safety orange and process black on off-white stock, plus a flat lawn illustration and three semantic state colours that only ever travel with words.

### Primary
- **Packet Orange** (#ff5f00): the packet field on the site front and the closing band; on the console only the primary action, the selected source and the draft outline on the map. Text on it is always On-packet ink (#141414, 6.0:1). Console hover deepens to #e65500 (4.97:1 with ink).

### Neutral
- **Process Ink** (#141414): type, rules, focus rings and the inverted primary button on the packet. Pure black (#000000) is the primary button's hover only.
- **Stock** (#f7f7f5) and **Panel** (#ecece8): page ground and the console's idle state block and inputs.
- **Muted** (#3d3d3a site, #45443f console): secondary text and table values.
- **Line** (#c9c8c2): the console's quiet hairlines between values and log rows, under the 2 px ink rules.
- **Black card stock** (dark theme): ground #141311, panel #1f1d1a, ink #f1efea, muted #c9c6bf site and #c4c1ba console, line #3a3833. Packet Orange is identical in both themes.

### Illustration
- **Printed lawn** (canvas): ground #e9e4d6, uncut grass #4c7431, cut grass #86b75a, stripes #a3d072 and #6f9f45, beds #8a5a3b, trunks #3b2a1c, ink path #141414; the console map key and tree crowns use #3d6128. The window keeps these values in both themes, like a printed picture on either stock.
- **Planting diagram** (packet back SVG): field #5f8f3c, pass #8fbf62, headland #6f9f46.

### Semantic
- **Stamp Red** (#c21d12): the printed STOPPED stamp, the site E-stop chip and the console stop button, the same red in both themes, white text (6.0:1).
- **State colours** (console only): ok #1d6b34 on #dcefdc, paused #7a4a00 on #ffe7bf, stopped #b3160c on #ffdcd6; dark stock ok #8fd6a0 on #16301d, paused #ffc56b on #3a2a0c, stopped #ff8a7d on #3d1410.

### Named Rules
**The One Ink Rule.** Packet Orange is the only accent. Green, amber and red exist only as machine state on the console and never decorate.

**The Word With the Colour Rule.** State colour never stands alone: every tinted state block carries its state word and reason, every log row its text.

## Typography

**Display Font:** Archivo Narrow (700), uppercase, the packet face for the wordmark, section heads and the stamp.
**Text Font:** Archivo (variable 100 to 900), a plain grotesque that reads as the packet's printed copy.
**Data Font:** JetBrains Mono (400 to 700) with tabular figures, only for live values and data: readouts, seeds, spec values, timestamps, kit address inputs.

All three are self-hosted woff2 with `font-display: swap`. Sans only; nothing slants.

### Hierarchy
- **Display** (700, fluid from 4.5rem to 8rem, line-height 0.8, -0.02em, uppercase): FURROW on the packet front only; on phones clamp(3.5rem, 22vw, 5.5rem).
- **Headline** (700, fluid from 2.25rem to 3.5rem, line-height 1, uppercase): packet back section heads and the closing band.
- **Title** (700, 1.75rem, line-height 1.05, uppercase): Sow, Spacing and Harvest panel heads.
- **Packet line** (Archivo 650, 1.75rem, line-height 1.12, -0.012em, balanced): the one line under the wordmark; 1.3125rem on phones.
- **Lede** (400, 1.3125rem, line-height 1.45, 44ch): one sentence under each section head.
- **Body** (400, 1.0625rem, line-height 1.55, 68ch measure): site copy.
- **Label** (600, 0.875rem): fact terms, table headers, notes, lot block.
- **Button** (700, 1rem, line-height 1): every pill.
- **Console state** (800, 2rem, line-height 1.05, -0.01em): the state word, the largest thing on the console.
- **Console body** (400, 1rem, line-height 1.45).
- **Data** (JetBrains Mono 500, 0.8125rem, tabular): readout tags and log timestamps; spec and proof values use the same face at the surrounding size.

### Named Rules
**The Live Value Rule.** JetBrains Mono marks a number the code produced. Labels, headings and buttons are never set in mono.

## Layout

The site sits in one centred column, `min(1240px, 100% - 2 * clamp(0.75rem, 3vw, 2.5rem))`. The packet front is a two-column grid (window, then a 17 to 22rem side column holding the packet line, both actions and the ruled facts), with the wordmark band above and the simulator controls below. At 960 px it stacks head, side, window, controls; at 640 px it reorders to head, line, actions, window (4:3), controls, facts so both actions sit inside the first phone screen. Packet back sections use a 12-column grid (spans of 7 and 5, or 7 and 4); the three back panels collapse to one column at 960 px, the contents list to two then one.

The spacing scale steps 0.5, 1, 1.5, 2.5, 4 and 7rem. Sections are separated by the largest step (7rem, 4rem on phones) and open with a 3 px ink rule.

The console is a full-height grid: a 320 to 400 px rail (state block, mission controls, simulated remote, live values, event log) and the map filling the rest under a tool bar and a colour key. At 860 px the rail dissolves into a single stack ordered state, map (4:3), controls, remote, values, log. At 420 px the primary action takes a full row and the brand word drops to the mark.

Both surfaces are designed to be as good at 390 px as on a desktop.

## Elevation & Depth

Flat. Nothing on either surface casts a shadow; depth comes from print devices only: the orange field against stock, 2 px and 3 px ink rules, the inset picture window with its 3 px ink border, and tinted state blocks. The STOPPED stamp sits over the window on a 70% stock wash with no blur. The only overlay is the console dialog, over a 55% ink backdrop.

### Named Rules
**The Printed Rule.** If it could not be printed in two inks on card stock, it does not belong: no shadows, glows, blur or glass.

## Shapes

Corners are softly die-cut. The packet front, the packet back frame, the closing band and dialogs use 14px; the picture window, lot block, stop chain boxes and console state block use 10px; inputs and the map hint 8px; readout tags 6px; key swatches 3px. Every control is a full pill (999px). Rules are 2px, with 3px for section tops, the window border, table head underlines and the packet back frame; the console's quiet hairlines are 1px.

The stamp is the world's one tilted form: rotated -8 degrees with a 5px red border, scaling in from 1.3 when a stop lands.

## Components

### Buttons
Printed pills, 2px border in the current ink, 48px tall.
- **Primary on the packet** (Get the design files): ink fill, orange text; hover goes to pure black.
- **Ghost on the packet** (Open the ops console): transparent, ink border and text; hover a 12% ink wash.
- **Console primary** (Start mission): orange fill and border, ink text; hover #e65500; disabled becomes a transparent outline in Line with Muted text.
- **Console default**: transparent with ink border; hover 8% ink wash, press 16%; disabled 40% opacity.
- **Stop** (site E-stop chip, console remote stop): Stamp Red fill, white text, the same in both themes; the console stop spans the remote grid at 56px.
- **Focus**: 3px ink outline offset 2 to 3px; on the packet the outline is On-packet ink.

### Chips and toggles
Simulator controls on the packet are 40px pills with an ink border; pressed (Mow running) inverts to ink fill with orange text. The console source switch (Simulator, Mower) is a segmented pill whose selected segment is orange; map tools invert to ink fill when pressed. The theme toggle is a 40px outline pill reading "Theme: system", cycling system, light, dark.

### Picture window (signature)
The live simulator, framed in a 3px ink border at 10px radius inside the packet, 16:9.6 on desktop and 4:3 on phones. The real core runs in WebAssembly and paints the printed lawn: uncut grass, cut stripes, the planned path ahead of the mower, unmown cells left visible. Live values sit along the bottom as ink readout tags in JetBrains Mono. A protective stop prints the STOPPED stamp with its reason; the run stays visible under it.

### Packet facts and spec tables
Ruled definition rows in On-packet ink: Label term, 700 value, small method note. The packet back panels and the evidence table are ruled tables with values right-aligned in tabular mono and a pb-note that labels simulated figures as simulated.

### State block (console signature)
A 10px tinted block holding the state word (2rem, 800) and its reason. Idle uses Panel with a Line border; ok, paused and stopped tint the ground and the border and colour the word, always paired with the word itself.

### Inputs and dialogs
Inputs are 44px, 8px radius, Panel fill, 2px Line border that turns ink on focus and stopped red when invalid, text in mono because they hold addresses and tokens. Checkboxes take the orange accent. Dialogs are stock, 2px ink border, 14px radius, max 420px.

### Event log
The run's timeline: a mono timestamp column (3.4rem) and the event text, separated by 1px Line rules; stop events in stopped red bold, pauses in amber.

## Do's and Don'ts

### Do:
- **Do** use Packet Orange (#ff5f00) as the one accent: a whole field on the site, the single primary action on the console.
- **Do** follow the system theme by default through `prefers-color-scheme`; apply a manual light or dark override only after the visitor presses the theme toggle, and remember it from then on.
- **Do** set every button and control as a full pill (999px).
- **Do** keep JetBrains Mono for live values and data only, with tabular figures.
- **Do** separate content with 2px and 3px ink rules and ruled tables before reaching for a box.
- **Do** pair every state colour with its word and reason.
- **Do** label simulated figures as simulated and link each number to the run or code behind it.
- **Do** check every layout at 390 px; it must be as good there as on a desktop.

### Don't:
- **Don't** use a serif face anywhere.
- **Don't** use italics anywhere, in the product or in its documents.
- **Don't** use em dashes anywhere, including this file; use a colon, a comma or a new sentence.
- **Don't** add a second accent colour, or use the state greens, amber or red as decoration.
- **Don't** put eyebrow labels or kickers above headings.
- **Don't** use gradient text, glows, drop shadows, blur or glass.
- **Don't** invent data: no customers, testimonials, prices, field results or user counts that do not exist.
- **Don't** use Deere green and yellow, the leaping deer, or anything that reads as Deere branding.
- **Don't** set the condensed display face below title size or in lowercase.

### Tell budget
Tells used, each with its reason:
1. **Nested cards, waived** (detector ignore on site/index.html): the packet's picture window holding the live simulator is part of the one printed object, not a card in a card; packet back panels use rules, not boxes.
2. **A facts row on the hero** (three ruled packet facts beside the window): a seed packet prints days to harvest on its front; every fact is a real simulated figure with its method under it, never a vanity stat.
3. **Uppercase condensed display**: it is the packet's lithographic type, held to the wordmark, section heads, panel heads and the stamp.
4. **Pill buttons everywhere**: the owner's fixed rule, kept consistent on both surfaces.
5. **A rotated stamp**: the printed STOPPED stamp is the world's own device for a protective stop and appears only when a stop happens.
