#!/usr/bin/env python3
"""Legibility checks for the text ramp.

Two separate defects made the UI's small text unreadable, and neither is a crash
or a failed assertion, so nothing caught them:

  1. The colour ramp was too dim. `faint` sat at 2.7:1 against the panel
     background and `muted` at 5.0:1 -- the first is well under the 4.5:1 floor
     for body text, which is why 13.5px labels looked like smudges.
  2. Glyph coverage was blended linearly. At 13.5px the bundled fonts (which
     ship without hinting instructions) rasterise to 94% partial-coverage
     pixels, so no stem ever reaches full intensity.

This pins both: the ramp's contrast ratios, and the presence of the stem
darkening that lifts partial coverage.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
THEME = ROOT / "src" / "theme.c"
DRAW = ROOT / "src" / "draw.c"

# Interior of a glass panel, which is what most body text sits on.
PANEL = (21, 20, 25)
MIN_BODY = 4.5      # WCAG AA for normal-size text
MIN_SMALL = 4.5     # our small labels are <=13.5px, so do not relax this


def rel_lum(c):
    def ch(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    r, g, b = (ch(x) for x in c)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    la, lb = rel_lum(a), rel_lum(b)
    hi, lo = max(la, lb), min(la, lb)
    return (hi + 0.05) / (lo + 0.05)


def main():
    ok = True
    theme = THEME.read_text(encoding="utf-8", errors="replace")

    # Brace-match the initialiser: the naive `\{.*?\}` stops at the first inner
    # colour literal and finds nothing.
    start = theme.find(".text")
    if start < 0:
        print("could not find the .text ramp in theme.c")
        return 1
    start = theme.index("{", start)
    depth, i = 0, start
    while i < len(theme):
        if theme[i] == "{":
            depth += 1
        elif theme[i] == "}":
            depth -= 1
            if depth == 0:
                break
        i += 1
    body = theme[start + 1:i]

    rows = re.findall(r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*\d+\s*\}", body)
    names = ["primary", "secondary", "muted", "faint", "on_accent"]
    if len(rows) < 5:
        print(f"expected 5 text tones, found {len(rows)}")
        return 1

    for name, rgb in zip(names, rows):
        if name == "on_accent":
            continue
        c = tuple(int(x) for x in rgb)
        ratio = contrast(c, PANEL)
        good = ratio >= MIN_SMALL
        ok &= good
        print(f"text.{name:<10} rgb{c!s:<16} contrast {ratio:5.2f}:1  "
              f"{'ok' if good else 'FAIL'}")

    draw = DRAW.read_text(encoding="utf-8", errors="replace")
    needed = {
        "stem darkening present": "STEM_DARKEN",
        "coverage LUT built": "build_coverage_lut",
        "glyph path uses the LUT": "g_cov_lut[m]",
    }
    for label, needle in needed.items():
        hit = needle in draw
        ok &= hit
        print(f"{label:<38} {'ok' if hit else 'FAIL'}")

    print("\ntext legibility ok" if ok else "\nTEXT LEGIBILITY FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
