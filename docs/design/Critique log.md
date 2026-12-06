# Critique log

Newest first. Every review round gets an entry: what was wrong, what changed, what is
still unproven. This is the note to read before proposing a redesign.

---

## 2025-12-06 · v0.2.0 build pass — what the renderer actually did wrong

Written after rendering all nine screens headlessly and reviewing each one. These are
implementation traps, not taste calls. Read this before touching layout code.

### Bugs found and fixed

| Symptom | Cause | Fix |
| --- | --- | --- |
| A hovered macro row rendered as a **solid white bar** | `color_a(rgba(255,255,255,8), 255)` overwrote alpha 8 with 255 | pass the intended alpha once; never re-alpha a colour that already carries one |
| Hero paragraph painted **under** the buttons | button Y came from a hardcoded offset, not measured text height | anchor buttons to the pane bottom, then draw the paragraph only if it clears them |
| Hero buttons **clipped by the pane edge** | a clamp pushed them past the hero's bottom | keep a `min_by` derived from measured text and size the hero first |
| Stat sparklines **ran through the hint line** | chart drawn at a fixed `bottom − 44` regardless of card height | chart gets the strip below `top + 86`; skipped entirely if under 14px |
| Macro list left **300px of dead space** | fixed row height plus a fixed cap | rows grow to fill the pane, clamped 62–96px |
| Assistant had a **void** before the footer | cards capped at 96px, leftover unused | cards cap at 92px; the remainder becomes a summary strip |
| Controls / Diagnostics became **giant empty boxes** | "fill all remaining height" applied uncritically | cap them at ~126–130px and give the surplus to the content cards |
| Compact overview **overflowed the window** | hero + stats + bottom row summed past the pane | hard vertical budget: hero first, bottom row takes the remainder, omitted below 112px |

### The lesson

Four separate bugs came from the same mistake: **laying out by guessed offsets
instead of measured boxes**. Every fix above is the same fix — measure the text, budget
space from the bottom of the pane upward, and let optional elements drop out when they
cannot fit.

> [!warning] Never write "fill the remaining height" without an upper bound.
> It produces a pane with one line of text floating in 400px of nothing. Cap it and
> redistribute, or fill the remainder with real content.

### Colour bug worth remembering

`Color` carries alpha. `color_a(x, 255)` does not mean "make opaque" — it means "make
**solid**", and it silently destroys any translucency set a moment earlier. One call
like that turned a glass row into a white slab.

### Verified

All seven screens render correctly at 1440×900 and 1024×700. Screenshots in
`docs/screenshots/` are generated from the real panels, not mockups.

---

## 2025-12-06 · v0.1.0 → v0.2.0 — "graphite was never requested"

**User feedback**

> "why did you use the same style as the royal website i never asked you to… i want it
> to look something like the second image, secondary base color i want it to be yellow
> its not called royal for no reason… liquid glass scheme."

**What was wrong**

1. The `0.1.0` theme was neutral graphite with a silver accent. It carried over the
   old consumer-site palette without being asked for. No brand, no hierarchy, and the
   accent was literally greyscale — nothing on screen said "press me".
2. Flat opaque cards on a flat opaque background. Zero depth, so the glass idea could
   never have worked.
3. Structure was a left sidebar rail. The reference uses a top pill nav, which is what
   lets the whole window read as one sheet.

**What changed**

- Palette rebuilt around gold `#f2c14e` on violet-black `#08070b`.
- Ambient bloom (gold key light + cool counter-blob) drawn behind every screen.
- `draw_glass_pane()`: tint → **top-edge highlight** → border → wide soft shadow.
- Radii raised: `sm` 8, `md` 12, `lg` 18, `xl` 24.
- Nav moved from left rail to a floating top bar with a gold active pill.
- Added sparkline, bar-row, arc-ring and bloom primitives to `draw.c`.
- `ui_stat_card` rebuilt to the reference's label / value / hint / micro-chart shape.

**Still unproven**

- `text_faint` readability on glass at 100 % DPI on cheap laptop panels.
- Whether the gold bloom reads at all on low-contrast displays (it is very low alpha).
- Real mouse-hover feel — the harness renders a single frame with no input.

**Lesson**

Do not import a palette from an unrelated project because it is "already there".
A neutral default reads as an unfinished decision.

---

## 2025-12-06 · pre-0.2.0 — baselines

Reference shot of the graphite build archived at `assets/royal-before-graphite.png`.
Kept only so the difference is auditable; there is nothing in it worth restoring.
