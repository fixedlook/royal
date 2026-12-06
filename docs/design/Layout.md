# Layout

## Window

Minimum 880×560. The layout is a single vertical stack — no left rail.

```
┌────────────────────────────────────────────────────────┐
│  ◉ ROYAL    [Home] Analytics …        ⌕  ?  ●  30 px   │  nav bar, 68 px
├────────────────────────────────────────────────────────┤
│                                                        │
│   page title                          [primary action] │  header, 64 px
│                                                        │
│   ┌──────────────┐ ┌──────────────┐ ┌──────────────┐   │
│   │              │ │              │ │              │   │  content grid
│   └──────────────┘ └──────────────┘ └──────────────┘   │
│                                                        │
└────────────────────────────────────────────────────────┘
```

## Margins

| Breakpoint | Outer margin | Card gap | Columns |
| --- | --- | --- | --- |
| ≥ 1280 px | 32 px | 18 px | 4 |
| 1080–1279 | 26 px | 16 px | 4 |
| 900–1079 | 20 px | 14 px | 2 |
| < 900 (min 880) | 16 px | 12 px | 2, nav labels collapse to icons |

## Grid

- Stat row: 4 equal cards, 108–126 px tall.
- Main area: 12-column base; typical split is 7/5 or 8/4.
- Hero pane spans full width, 300–340 px tall.

## The overhang

One element per screen may break the margin of the pane it sits over — a floater with
12–20 px of offset outside the parent's edge. This is the reference's signature move
(the "Pending Tasks" card). Overuse it and the layout looks broken; use it once and it
looks designed.

## Spacing scale

`4 · 8 · 12 · 16 · 20 · 24 · 32 · 40 · 56`

Only these values. Anything else is a bug, not a taste.

## Related

[[Components]] · [[Visual language]]
