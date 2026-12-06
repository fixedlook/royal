# Typography

Three families, all embedded in the exe (no runtime font loading). Chosen to work at
small sizes on a software rasteriser.

| Role | Family | Weights | Notes |
| --- | --- | --- | --- |
| Display | **Syne** | 700, 800 | geometric, slightly quirky; used for headings and big numbers |
| Body | **Manrope** | 400, 600, 700 | neutral, excellent at 13–15 px |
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
| `display_md` | 26 | Syne 700 | sentence | 0 | stat values |
| `display_sm` | 19 | Syne 700 | sentence | 0 | card titles |
| `heading` | 15.5 | Manrope 700 | sentence | 0 | row titles |
| `body_lg` | 14.5 | Manrope 400 | sentence | 0 | hero paragraph |
| `body` | 13.5 | Manrope 400 | sentence | 0 | default copy |
| `small` | 12.5 | Manrope 600 | sentence | 0 | button labels |
| `micro` | 11 | Manrope 600 | **UPPER** +0.8 px | 8 % | section labels, badges |
| `mono` | 12 | Geist Mono 400 | UPPER | 6 % | stat labels, meta |
| `mono_small` | 10.5 | Geist Mono 400 | UPPER | 10 % | kbd hints, axis labels |

## Rules

- **Micro labels are uppercase and tracked.** They are the connective tissue; keep them
  faint (`text_faint`) so they never compete with values.
- **Never bold body copy.** Emphasis comes from size and colour, not weight — Manrope
  700 at 13 px turns into a smudge on this rasteriser.
- **Numbers are monospace only when compared** (step counts, durations in a list).
  Hero stats use Syne.
- Line height: 1.45× for body, 1.15× for display.
- Max paragraph width ~62 characters; the hero paragraph is capped at 480 px.

## Related

[[Color]] · [[Components]]
