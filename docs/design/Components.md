# Components

Every component is drawn by the software renderer in `src/draw.c` and composed in
`src/ui.c`. No widget library and no image assets at all — even the brand mark
is procedural. The only embedded binaries are the fonts.

## Pane (tier 1)

The workhorse. Cards, rails, the nav bar.

```
radius      18 px  (24 for hero panes)
fill        glass   #1b1a20 @ 62 %
border      1 px    glass_edge  white @ 11 %
top edge    1 px    glass_hi    white @ 14 %  ← only the top inner edge
shadow      0 8 24  black @ 26 %
padding     20–26 px
```

The top-edge highlight is non-negotiable. It is the single strongest glass cue, and it
costs one 1 px rounded rect.

## Floater (tier 2)

Toasts, tooltips, menus, and any panel allowed to overhang. Darker and brighter-edged
than a pane so it detaches from the layer below.

```
fill        float      #211f26 @ 88 %
border      1 px       float_edge white @ 16 %
shadow      0 14 34    black @ 40 %
```

## Nav bar

Horizontal, glass, at the top of the window — not a left rail.

- Logo lockup left: gold spiral mark + `ROYAL` in Syne 19.
- Items centre: label only, `text_muted`; active item gets a **gold pill** behind it
  (`accent` @ 14 %) plus a 2 px gold bar on the pill's bottom edge.
- Right cluster: Help / About icon buttons, then a gold-ringed avatar-ish status dot.

## Buttons

| Style | Fill | Text | Use |
| --- | --- | --- | --- |
| Primary | `accent` | `accent_text` | one per screen, max two |
| Secondary | glass tint + border | `text_primary` | supporting action |
| Ghost | transparent | `text_secondary` | tertiary, icon-only |

- Height 38–44 px, radius `radius_md` (12 px).
- Icon + label gap 8 px; icon 16 px, stroke 1.6 px.
- Hover: primary widens its glow to a 22 % gold shadow; secondary brightens fill 6 %.
- Pressed: use `accent_lo` / `surface_lo`. Never scale.

## Stat card

Matches the reference's "Active Projects" card: a tiny uppercase label, a large value,
one quiet hint line, and a micro-chart in the lower half.

```
ACTIVE MACROS            ← micro, text_faint
03                       ← display_md, text_primary
of 5 in library          ← small, text_muted
▁▂▃▅▇ sparkline          ← info @ 70 %, 28 px tall
```

No icons in the corner. The reference has none, and they add noise.

## Charts (new)

Three primitives, all deterministic (no RNG in the render path):

1. **Sparkline** — polyline through 8–12 normalised points, 1.6 px, `info`, with a
   soft fill beneath at 18 %.
2. **Bars** — rounded 4 px columns, active bar in `accent`, the rest `info` @ 35 %.
3. **Ring** — `draw_ring` arc from −90°, track at white @ 8 %, progress in `accent`,
   value centred in Syne 19.

Charts are decorative telemetry for now; they must never imply the macro engine is
running when it is not.

## Inputs

- **Toggle** — 38×22 track, pill, gold when on with a near-black knob.
- **Slider** — 4 px track, gold fill, 6–8 px knob in `text_primary`.
- **Segmented** — glass well, active segment a raised pane inside it.

## Glyph rasterisation

Every glyph is rasterised by stb_truetype at **3×** the target size and then
box-filtered down to device pixels *before* the stem-darkening coverage LUT is
applied. Two details matter:

- **Downsample first, darken second.** Darkening the 1× mask amplifies whatever
  fragmentation is already there; averaging 9 subsamples rebuilds a true coverage
  value, so the LUT then pushes a coherent stroke darker instead of scattering
  partial-alpha specks.
- **Only glyphs are supersampled.** Panels, borders and icons are already drawn
  from analytic distance fields, so they do not need it — and supersampling the
  whole frame (tried first) made shapes *softer*, not text clearer.

Layout stays in **logical** pixels. The pen advances by the 1× advance width, the
supersampled mask is scaled back by `1/3`, and `stbtt`'s reported bitmap-box
`x0` is added as-is because it already encodes the left side bearing.

## Related

[[Color]] · [[Layout]] · [[Visual language]]
