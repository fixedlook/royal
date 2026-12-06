# Visual language

The reference is `assets/reference-liquid-glass.png`. What makes it work, in order of
importance — this is the checklist any new screen must pass.

## 1. Light comes from outside

The app is not lit by a light inside the window. There is a **large, soft, coloured
bloom behind the whole interface** (in the reference: cool blue behind a near-black
shell). Everything sits on top of it.

- Royal's bloom is **warm gold** (`#f2c14e` at very low alpha) with a cool counter-blob
  (`#3a3f6b`) to keep it from going muddy orange.
- Bloom is drawn once, before any surface, and never again.
- Glass panels let a little of it through — that is the entire effect. If a panel is
  opaque, it is not glass.

## 2. Glass has three layers

Every translucent surface is built the same way, in this order:

1. **Tint** — a low-alpha fill slightly lighter than the backdrop.
2. **Top edge highlight** — a 1 px line at ~14% white along the top inner edge only.
   This is what reads as "pane of glass" rather than "rectangle".
3. **Outer border + soft drop shadow** — the border is ~8% white; the shadow is large
   (16–30 px spread), very soft, and offset downward.

Optionally a **specular sweep**: a diagonal band of light across the upper-left corner
at 2–4% alpha. Use on hero surfaces only.

> [!tip]
> Curvature sells glass. Corners are **14–24 px**, never 6. The reference's cards are
> almost pill-like at the small sizes.

## 3. Depth ordering

Three tiers, and a surface must belong to exactly one:

- **Tier 0 — backdrop.** The bloom. No borders.
- **Tier 1 — panes.** Cards, rails, the nav bar. Glass fill, hairline border, soft shadow.
- **Tier 2 — floaters.** Menus, toasts, tooltips, and any panel that *overhangs* another
  surface. Heavier blur feel: darker tint, brighter border, deeper shadow, and they may
  break the margin of the pane beneath them.

The reference's "Pending Tasks" panel deliberately hangs off the right edge of the
card below it. That break is what makes the composition feel layered rather than
tabular.

## 4. Motion is slow and heavy

- Fades 180–260 ms, `smoothstep`, never linear.
- Screens slide 12–18 px with a fade, not a full-width sweep.
- Gold glow on hover: the shadow grows, the fill brightens ~6%. No scaling — scaling
  a software-rendered card looks cheap.
- A slow ambient drift on the bloom (0.05 Hz) is welcome; it stops the app feeling
  like a static screenshot.

## 5. Density

The reference breathes. Generous padding (20–28 px inside cards), one idea per card,
numbers large and labels tiny. Do not fill space — an empty lower third inside a
pane is fine if the content above it is confident.

## Anti-patterns (learned the hard way)

- **Flat opaque grey cards on flat grey background.** That was `0.1.0`; it reads dead.
- **A left sidebar rail.** The reference uses a horizontal pill nav; it makes the whole
  window feel like one continuous sheet of glass.
- **Desaturated silver accent.** No hue means no brand.
- **Hairline borders at 100% white.** They look like wireframes. Cap border alpha ~10%.
- **Text on gold without checking contrast.** Gold is bright — body text on it must be
  near-black (`#1a1405`), never grey.

## Related

- [[Color]] · [[Typography]] · [[Components]] · [[Layout]]
