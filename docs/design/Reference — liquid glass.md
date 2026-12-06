# Reference — liquid glass

![[reference-liquid-glass.png]]

Source: user-supplied inspiration, 2025-12. Not a UI to copy literally — a set of
properties to translate. It is a light-on-dark dashboard: floating window, ambient
cool bloom, glass cards, one cool data hue, generous radii.

## What to take

| Observed | Translation into Royal |
| --- | --- |
| Big soft coloured bloom behind a near-black shell | Warm gold bloom + cool counter-blob behind every screen |
| A single rounded container with everything inside it | Opaque-for-now window frame; internal panels float on the bloom |
| Horizontal pill nav in a glass bar | Nav bar across the top, active item as a gold pill |
| Cards with bright top edges and soft shadow | `ui_glass()` — 1 px top highlight is the key detail |
| Overhanging "Pending Tasks" panel | One overhang floater per screen (toast, or a stats panel) |
| Blue line chart + faint area fill + bar row + progress ring | Sparkline, bars, and ring primitives in `draw.c` |
| Tiny grey uppercase labels over large values | Existing ramp fits; keep labels `text_faint` |
| Progress shown as segmented steps | Segmented bar with a filled gold portion |
| Corner radius ~18–24 px | `radius_lg` / `radius_xl` raised from 14 / 20 |

## What to reject

- **The blue as a brand colour.** Blue stays a *data* hue (`info`); gold owns the brand.
- **The tiny 1024-wide canned screenshot look.** Royal is a real resizable window.
- **Checkbox task lists.** Royal's domain is macros, not tasks — the equivalent
  repeating row is a macro row with a hotkey and step count.
- **Glass everywhere.** If every surface is translucent nothing reads as layered. Only
  tier-1 panes and tier-2 floaters get glass; the backdrop stays solid.

## Colour mapping

```
reference blue bloom   →  gold #f2c14e @ 7 %  +  violet #2c2a5e @ 9 %
reference card fill    →  #1b1a20 @ 62 %
reference borders      →  white @ 11 %
reference data blue    →  info #8fa8d8
reference white text   →  warm white #f6f3ea
```

## Related

[[Visual language]] · [[Color]] · [[Critique log]]
