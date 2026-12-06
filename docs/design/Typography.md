# Typography

Three families, all embedded in the exe (no runtime font loading). Chosen to work at
small sizes on a software rasteriser.

| Role | Family | Weights | Notes |
| --- | --- | --- | --- |
| Display | **Syne** | 700, 800 | geometric, slightly quirky; used for headings and big numbers |
| Body | **Manrope** | 400, 600, 700 | neutral, tuned here for 15.5 px body copy |
| Data | **Geist Mono** | 400, 500 | labels, durations, step counts, kbd hints |

> [!tip] Why Syne for numbers
> Big stats in Syne 700 have a rounder, more jewel-like feel than a grotesk — it matches
> the glass-and-gold direction. Monospace is reserved for anything the user might
> count or compare.

## Ramp

Sizes are logical px at 100 % scale; DPI scaling is handled by the renderer.

| Token | Size | Family | Case | Tracking | Use |
| --- | --- | --- | --- | --- | --- |
| `display_xl` | 44 | Syne 800 | sentence | −1 % | hero headline |
| `display_lg` | 34 | Syne 700 | sentence | −0.5 % | page title |
| `display_md` | 26 | Syne 500 | sentence | 0 | stat values |
| `display_sm` | 19 | Syne 600 | sentence | 0 | card titles |
| `heading` | 16.5 | Manrope 700 | sentence | 0 | row titles |
| `body` | 15.5 | Manrope 400 | sentence | 0 | default copy |
| `body_med` | 15.5 | Manrope 500 | sentence | 0 | emphasised copy |
| `body_semi` | 15.5 | Manrope 600 | sentence | 0 | button labels |
| `mono` | 13 | Geist Mono 400 | UPPER | 6 % | stat labels, meta |
| `mono_small` | 11.5 | Geist Mono 400 | UPPER | 10 % | kbd hints, axis labels |

### Why body text is 15.5 px

Manrope's em is 2000 units. At 13.5 px one device pixel covers **148 units**, so a
~100-unit stem is only **0.68 px** wide — narrower than a pixel. No rasteriser can
draw that as a solid stroke, so at the old size nav labels and captions broke into
partial-alpha fragments (the "torn" look). 15 px still only reaches 0.75 px, which
is why bumping brightness never helped: the stroke was never solid to begin with.
15.5 px puts a stem at ~0.78 px, and [[Components#Glyph rasterisation|glyph
supersampling]] then rebuilds a smooth envelope on top of it. **Size and stroke
envelope are the levers here, not colour.**

## Rules

- **Micro labels are uppercase and tracked.** They are the connective tissue; keep them
  faint (`text_faint`) so they never compete with values.
- **Never bold body copy.** Emphasis comes from size and colour, not weight — Manrope
  700 at small sizes turns into a smudge on this rasteriser.
- **Numbers are monospace only when compared** (step counts, durations in a list).
  Hero stats use Syne.
- Line height: 1.45× for body, 1.15× for display.
- Max paragraph width ~62 characters; the hero paragraph is capped at 480 px.

## Related

[[Color]] · [[Components]]
