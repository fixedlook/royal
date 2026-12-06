# Color

Yellow is the secondary base colour: it is the accent, the light source, and the brand.
Everything else recedes. Values below are the single source of truth and mirror
`src/theme.c` exactly — if they disagree, the code is wrong.

## Backdrop

| Token | Hex | Use |
| --- | --- | --- |
| `bg` | `#08070b` | window base, near-black with a faint violet cast |
| `bg_deep` | `#06050a` | recessed wells, scroll gutters |
| `bloom_gold` | `#f2c14e` @ 7 % | the warm light behind everything |
| `bloom_cool` | `#2c2a5e` @ 9 % | counter-blob, upper right, stops the warmth going muddy |

> [!note] Why violet, not pure black
> Gold over pure black looks metallic and cheap. A violet-black base makes the yellow
> read as *lit* rather than *painted*.

## Glass

| Token | Value | Use |
| --- | --- | --- |
| `glass` | `#1b1a20` @ 62 % | tier-1 pane fill (cards, nav bar) |
| `glass_hi` | white @ 14 % | 1 px top-edge highlight — the "pane" cue |
| `glass_edge` | white @ 11 % | pane border |
| `float` | `#211f26` @ 88 % | tier-2 floaters (menus, toasts, overhang panels) |
| `float_edge` | white @ 16 % | floater border |
| `surface_lo` | `#121117` @ 85 % | inset wells, track backgrounds |

## Gold

| Token | Hex | Use |
| --- | --- | --- |
| `accent` | `#f2c14e` | primary button, active nav, focus ring, key numbers |
| `accent_hi` | `#ffd977` | hover |
| `accent_lo` | `#d9a52e` | pressed |
| `accent_text` | `#1a1405` | text/icons **on** gold — near-black, never grey |
| `gold_glow` | `#f2c14e` @ 22 % | shadow bloom under primary actions |

Contrast: `accent_text` on `accent` ≈ 10:1. `accent` on `bg` ≈ 9:1. Both pass AA for
body text.

## Text

Warm whites, not clinical white — they sit next to gold.

| Token | Hex | Use |
| --- | --- | --- |
| `text_primary` | `#f6f3ea` | headings, values |
| `text_secondary` | `#beb8a8` | body copy |
| `text_muted` | `#8a8578` | labels, inactive nav |
| `text_faint` | `#5f5b52` | meta, timestamps, hints |
| `text_on_accent` | `#1a1405` | see `accent_text` |

## Signals

Deliberately kept away from gold so status never reads as brand.

| Token | Hex | Meaning |
| --- | --- | --- |
| `ok` | `#7fbf9a` | loop armed, clean run |
| `warn` | `#e08f5a` | needs attention (orange, not yellow) |
| `danger` | `#d9645e` | destructive, failed run |
| `info` | `#8fa8d8` | charts, timelines, secondary series |

## Chart palette

The reference uses one cool hue for all data, with opacity variance instead of a
rainbow. Do the same.

- Series 1 (primary): `info` `#8fa8d8`
- Series 1 fill: `info` @ 18 %
- Grid: white @ 6 %
- Axis labels: `text_faint`

## Rules

1. Gold means **actionable**. Never use it for a passive label.
2. Never place gold text on gold glass without a hairline separating them.
3. Signal colours never appear as fills larger than a badge or a 2 px bar.
4. If a screen has no primary action, it gets no gold at all — the nav pill is enough.

## Related

[[Visual language]] · [[Components]]
