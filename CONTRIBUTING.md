# Contributing

## Building

```bash
pip install ziglang pillow fonttools brotli
python3 tools/embed_assets.py   # only needed after touching assets/
./build.sh                      # -> build/Royal.exe
```

## Looking at the UI without Windows

The renderer is platform independent, so the whole app can be painted on Linux:

```bash
./tools/screenshot.sh           # -> .artifacts/shots/*.png
```

That harness runs the exact same `shell_frame()` the Windows build runs, so a
screenshot is an honest preview.

## Style

- C11, no third-party UI framework, no allocation in the frame loop.
- Every screen is one function in `src/ui_panels.c`; widgets live in `src/ui.c`.
- Colors, radii and type sizes come from `src/theme.h` — do not hardcode them
  in panels.
- Keep the executable dependency-free: if a library is needed, vendor it under
  `vendors/` with its license.

## Commits

Small commits with a one-line summary. The CI builds the exe and smoke-tests it
under Wine on every push; a red build blocks the preview release.
