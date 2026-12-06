# Roadmap

Royal is built in small, verifiable steps. Each milestone ends with a signed
build in the `preview` release.

| Version | Focus | State |
| --- | --- | --- |
| 0.1.0 | Native shell, design system, all screens, embedded assets, CI + smoke test | **done** |
| 0.2.0 | Real recorder: low-level hooks, live step capture, timeline editing | next |
| 0.3.0 | Runtime: replay loop, hotkeys, focus guard, drift-free timing | |
| 0.4.0 | Library: persistence to `%APPDATA%\Royal`, import/export, binding UI | |
| 0.5.0 | Assistant: deterministic cleanup passes on a recording | |
| 0.6.0 | AutoHotkey export: one readable `.ahk` file per macro | |
| 0.7.0 | Screen checks: wait on a pixel or region instead of fixed delays | |

## Notes on each step

**0.2.0 — Recorder.** A `WH_MOUSE_LL`/`WH_KEYBOARD_LL` hook captures events with
timestamps and a window-relative coordinate space, so a replay still lands
correctly if the game window moves. Raw events get grouped into steps:
`Wait`, `Click`, `Key`, `Scroll`, `Move`. The timeline becomes editable
(reorder, retime, delete) before saving.

**0.3.0 — Runtime.** Playback uses a monotonic clock and `SendInput` batches so
long waits do not drift. Hotkeys: F6 arm/pause, F7 stop, F8 focus Royal, Esc
cancel. The focus guard stops input within one frame of the game window losing
focus, and the overlay shows run count and the current step.

**0.4.0 — Library.** Plain JSON per macro plus a small index file. Names,
descriptions, hotkeys and enabled state persist; the Macros screen becomes real
instead of fixture data.

**0.5.0 — Assistant.** No cloud model: a set of deterministic passes over the
captured steps (collapse duplicate clicks, merge waits under a threshold, flag
retry branches, suggest screen checks where a fixed wait is suspicious). Each
suggestion shows a before/after diff and is applied only when you confirm.

**0.6.0 — AutoHotkey.** Emit a readable script per macro (`F6::`, `Send`,
`Sleep`, `MouseMove`) with a header comment that states what the macro does.
Royal's own runtime does not depend on AutoHotkey being installed.

**0.7.0 — Screen checks.** Optional region grabs before a step, with tolerance,
so loops survive loading screens and variable animations. This is where the
project stops being a dumb replayer and starts adapting — still without reading
game memory or automating decisions you did not record.
