# Royal

Royal is a desktop control surface for **user-recorded** Windows macros — the repetitive click loops in simulator and tower-defense games, raid retries, and other chores.

You record the loop once. Royal replays it with clean timing, the Assistant proposes cleanup steps for the parts that break, and the runtime stays visible and interruptible the whole time. Nothing is injected into the game: Royal sends ordinary mouse and keyboard input, only while you have it armed.

> **Status:** foundation build (`0.1.0`). The native shell, design system and all screens exist. Capturing, replaying and the suggestion engine are stubbed and land in the next iterations — see [ROADMAP.md](ROADMAP.md).

![Overview](docs/screenshots/overview.png)

## Download

Every push builds `Royal.exe`:

1. Open the **[preview release](../../releases/tag/preview)** and download `Royal-windows-x64.zip` (unzip it, then run `Royal.exe`), or
2. Open **Actions → build → latest run → Artifacts → `Royal-windows-x64`**.

Each push publishes a versioned release from the `VERSION` file (`v0.3.0`, `v0.4.0`, …) and a smoke job launches the exe under Wine on every build to verify the window renders.

**You only need to download it once.** Open **About → Install** and Royal updates itself in place from then on — see [docs/UPDATES.md](docs/UPDATES.md).

It is a single self-contained executable (~1 MB). No .NET, no Electron, no installer, no runtime to install. Windows 10/11, x64.

The exe can also render and save its own frame without a desktop session, which is how CI checks it:

```
Royal.exe --screenshot frame.bmp --size 1440x900
```

## What works in this build

- **Native Windows app.** Plain Win32 window, per-monitor DPI aware, dark title bar, software renderer, 60 fps idle loop with a 12 ms frame budget.
- **Design system.** Royal gold on a violet-black glass shell: ambient bloom behind every screen, translucent panes with a bright top edge, Syne / Manrope / Geist Mono embedded in the binary, procedural vector icons. Tokens live in one file (`src/theme.h`); the full spec lives in [`docs/design/`](docs/design/Home.md) as an Obsidian vault.
- **Navigation shell.** Floating top nav with a gold active pill: Overview, Macros, Recorder, Assistant, Settings, plus in-app Manual and About. Ctrl+1…5 jumps between screens.
- **Charts.** Sparkline, bar-row and progress-ring primitives drawn by the software renderer, used for session telemetry.
- **Real interactions.** Working toggles, slider, segmented controls, navigation transitions, toast messages, hover and press states.
- **Everything embedded.** Fonts and artwork are compiled into the exe (`tools/embed_assets.py`), so there are no external files to lose.

## Screens

| Screen | Purpose |
| --- | --- |
| Overview | Session snapshot: active macros, runs, average loop, interruptions, next loop |
| Macros | Your library: filter by type, search, arm or edit a recording |
| Recorder | Start/stop a capture, collapse idle time and focus-pause options, live step list |
| Assistant | Pick a recording, see proposed cleanup steps and apply them |
| Settings | Input backend (native or AutoHotkey export), overlay, focus pause, playback speed, diagnostics |
| Manual / About | How it works, changelog, version and the honest legal note |

| Macros | Recorder |
| --- | --- |
| ![](docs/screenshots/macros.png) | ![](docs/screenshots/recorder.png) |

| Assistant | Settings |
| --- | --- |
| ![](docs/screenshots/assistant.png) | ![](docs/screenshots/settings.png) |

## What Royal is not

Royal is **not** a bot that plays games for you, reads game memory, or evades anti-cheat. It replays input *you* recorded, and the runtime is always visible and interruptible. Automating gameplay can violate a game's terms of service — use Royal only where you're allowed to. The full disclaimer is in the app under **About**.

## Build from source

The UI is plain C (no framework) and cross-compiles to a single Windows executable with `zig cc`, so you can build it on Windows, macOS or Linux.

```bash
# 1. get zig (any 0.14+ release)
pip install ziglang          # or download from ziglang.org

# 2. regenerate the embedded asset pack (fonts + artwork)
pip install pillow fonttools brotli
python3 tools/embed_assets.py

# 3. build
./build.sh                   # -> build/Royal.exe   (build.bat on Windows)
```

`build.sh debug` produces an unstripped build.

### Layout

```
src/
  main.c            entry point + frame loop
  platform.h        OS abstraction (window, events, framebuffer)
  platform_win32.c  Win32 backend: DIB framebuffer, DPI, input
  platform_linux.c  X11 backend for local previews (not shipped)
  app.c/app.h       application state and navigation
  draw.c/draw.h     software renderer: shapes, AA text, icons, bitmaps
  ui.c/ui.h         widgets: buttons, toggles, sliders, tabs, badges
  ui_shell.c        sidebar, top bar, content frame, toasts
  ui_panels.c       every screen
  assets.c          decodes the embedded font pack and artwork
  asset_data.c      generated byte arrays (do not edit)
  theme.c/theme.h   design tokens: colors, radii, type scale
  zlib_impl.c       tiny inflate, so the exe has no dependencies
  shot_linux.c      headless screenshot harness for Linux CI
assets/
  fonts/            source WOFF2 files (SIL OFL, licenses in assets/licenses)
  royal.ico         app icon (also embedded in the exe)
tools/
  embed_assets.py   packs fonts + artwork into src/asset_data.c
  screenshot.sh     renders every screen to .artifacts/shots
vendors/stb/        stb_truetype / stb_image_write (public domain)
```

## Contributing to the look

- Colors and radii: `src/theme.c`, tokens declared in `src/theme.h`.
- Type scale: `g_type` in `src/theme.c`.
- Screens: one function per screen in `src/ui_panels.c`.
- Widgets: `src/ui.c`.

Render every screen after a change and compare:

```bash
./tools/screenshot.sh && ls .artifacts/shots
```

## Roadmap

- [x] **0.1.0** Native shell, design system, all screens, embedded assets, CI that ships the exe
- [ ] **0.2.0** Real recorder: low-level mouse/keyboard hooks, step capture, timeline editing
- [ ] **0.3.0** Runtime: replay loop, pause/resume hotkeys, focus guard, drift-free timing
- [ ] **0.4.0** Library: persist macros to `%APPDATA%\Royal`, import/export, hotkey binding
- [ ] **0.5.0** Assistant: deterministic cleanup passes (collapse clicks, merge waits, guard retries)
- [ ] **0.6.0** AutoHotkey export: write a readable `.ahk` script per macro
- [ ] **0.7.0** Vision checks: wait on a screen pixel/region instead of fixed delays

## License

Code: MIT. Fonts: SIL OFL 1.1 (see `assets/licenses`). Icons and the brand mark are drawn procedurally in code, so the exe carries no third-party artwork.
