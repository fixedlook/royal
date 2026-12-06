# Royal — Design Memory

This vault is the visual memory for **Royal**, a native Windows macro-replay tool.
Open it in Obsidian (`Open folder as vault` → select `docs/design`) or just read the
Markdown. Every design decision should land here so the look stays consistent as the
code changes.

## North star

**Liquid glass, lit by a royal yellow.** Dark, calm, jewel-like. Surfaces are
translucent panes floating over an ambient glow — never flat slabs of grey. Gold is
the only saturated colour in the interface, and it is used sparingly: one primary
action per screen, one active nav item, one focus ring.

> [!warning] Rule zero
> Yellow is the brand, not decoration. If gold appears more than ~3 times on a
> screen, it stops meaning "the thing you should press".

## Read in this order

| Note | What it holds |
| --- | --- |
| [[Visual language]] | The look: glass, light, depth, motion |
| [[Color]] | Exact tokens with hex values and intent |
| [[Typography]] | Type ramp, tracking, casing rules |
| [[Components]] | Cards, buttons, nav, inputs, charts |
| [[Layout]] | Grid, spacing, responsive breakpoints |
| [[Reference — liquid glass]] | The inspiration shot, annotated |
| [[Critique log]] | What we got wrong and what we changed |

## Standing preferences (from the user)

- **Secondary base colour is yellow.** It is called Royal for a reason.
- **Liquid glass scheme.** Translucency, depth, soft light — see the reference.
- Wants to be able to review the running exe and give feedback each round.
- Do not reuse the old website's graphite/silver look. It was never requested.

## Current status

- `0.2.0` — **gold and glass shipped.** Top pill nav, ambient bloom, glass panes with
  top-edge highlights, sparkline/bar/ring chart primitives, overhanging floater on
  Overview. All seven screens verified at 1440×900 and 1024×700.
- Previous look preserved at `assets/royal-before-graphite.png` for comparison.
- Headless renderer: `./tools/screenshot.sh` → `.artifacts/shots/*.png`.

## How to change a design token

All colour and geometry live in **`src/theme.c`**; names are declared in
`src/theme.h`. Nothing else should hardcode a colour. After editing, run:

```sh
./tools/screenshot.sh        # renders every screen to .artifacts/shots
```

Then compare against [[Reference — liquid glass]] and update [[Critique log]].
