# Critique log

Newest first. Every review round gets an entry: what was wrong, what changed, what is
still unproven. This is the note to read before proposing a redesign.

---

## 2025-12-06 · v0.4.0 — third report of the same update loop

**Reported as** the loop again, after two releases claiming to fix it: downloads,
closes, never reopens, reopened by hand it is still the old version, and it asks to
be moved to the update folder again.

**The sentence that solved it**

> "it closes the app but it doesnt open it again ... still in the old version"

If the swap had run, even a failed relaunch would leave the *new* version on disk.
Still being old means **nothing was ever swapped**, which means the helper never
did its job. Everything I had fixed in v0.3.7/v0.3.8 was downstream of a helper
that was not running at all.

**Three faults**

1. **The helper path was unquoted.** `se.lpParameters = script` hands cmd.exe a raw
   `C:\Users\John Smith\AppData\Local\Royal\royal-update.cmd`. Account names
   with a space are common, and cmd splits the line there: it tried to run
   `C:\Users\John`. Instant failure, no log. The app had already quit — because
   `ShellExecuteEx` succeeded, and it only started cmd.exe.
2. **The app quit on faith.** There was no check that the helper did anything. The
   only record was the helper's log, which does not exist when the helper never
   starts. The failure was structurally unobservable.
3. **The wait loop was wrong three ways.** `tasklist | find "<pid>"` is a substring
   match, so PID 4568 also matched 14568 and unrelated columns — it could wait
   forever on a dead process. The replacement matched tasklist's English status
   text, which never matches on a non-English Windows. Redirecting tasklist to a
   file failed too: it writes that INFO line to stdout, so the file is never empty.

**Fixes**

| | change |
|---|---|
| path | `/c "<path>"` |
| trust | wait for the helper's first log line before quitting; stay open with an error if it never appears |
| waiting | retry the **file move** instead of polling process lists — Windows fails the move while the exe is held, which is the exact condition that matters |
| watchdog | same probe, and 4s → 10s (4s is shorter than a cold start under antivirus) |

**Diagnostics, because three blind rounds was the real failure**

`%LOCALAPPDATA%\Royal\royal-trace.txt` now records the exact command line, the
`ShellExecuteEx` result and error code, the handshake outcome, and on each start the
version, managed status and previous attempt's result. The helper's log is renamed
to `royal-update.prev.log` instead of deleted, so evidence survives.

**Guards** — five new, each from a bug above, each verified to fail against the old
source: quoted helper path, no substring PID matching, retry-based swap,
quit-after-handshake, every failure path relaunching.

**Lesson**

Three releases, three "root causes", because each time I fixed the most *plausible*
next failure instead of establishing what actually happened. The word "again" in a
report should stop the patching and start the instrumentation. With a trace file
and a handshake, the next failure names itself instead of needing another three
guesses — and the app no longer commits to quitting before the work is verified,
so the worst case is now a visible error rather than a closed window.

**Still unproven**

- cmd.exe cannot run in this harness. The quoting fix follows documented parsing
  rules, not an executed test. That is precisely why the handshake exists: if the
  helper still fails to start for any other reason, the app stays open and says so.

---

## 2025-12-06 · v0.3.9 — "pixelated/blurry, especially small text, thin borders, icons"

**Reported as** a persistent softness across everything small, after several rounds
of UI work that changed nothing. That "everything at once, uniformly" shape is the
tell: text, hairlines and icons share no rasteriser, so a defect in all three is
not a drawing defect. It is one surface being resampled.

**Root cause: DPI awareness was declared after the window existed**

```c
line 276:  p_set_ctx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
line 288:  RegisterClassExW(&wc);      /* awareness latches here     */
line 323:  CreateWindowExW(...);
line 332:  p->scale = GetDpiForWindow(hwnd) / 96.f;   /* always 1.0 */
```

Windows latches a process's DPI awareness at the first USER32 call that touches a
window. Every call after that returns FALSE. The return value was not checked, so
the app ran **DPI-unaware for its entire life**.

Consequence on a 150 % display:

| | value |
|---|---|
| virtual client area Windows reports | 960 × 600 (not 1440 × 900) |
| `GetDpiForWindow` | 96 → `scale` = 1.0 |
| glyph raster size | 15.5 px, in a buffer DWM will scale |
| what the user sees | 960 × 600 bilinearly stretched to 1440 × 900 |

Which is why text looked crunchy *and* borders looked soft *and* icons looked
mushy, and why v0.3.5/v0.3.7 (size, supersampling, brightness) never fixed it:
they were sharpening pixels that were about to be thrown away and resampled.

**The fix**

Declare awareness first, in a helper called before anything creates a window:

1. `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)` — Win10 1703+
2. `SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE)` — Win8.1, via shcore
3. `SetProcessDPIAware()` — Vista+ fallback

All three resolved through `GetProcAddress`. Verified against the real import
directory of the built exe: none of them (nor `GetDpiForSystem`,
`AdjustWindowRectExForDpi`) are load-time imports, so the exe still starts on
Windows older than the APIs it prefers.

**Why this took three releases**

The v0.3.7 note claimed the DPI fix. It scaled the *window request* by system DPI
but awareness was still inactive, so the virtualised size was scaled again -- the
change was not just ineffective, it compounded the error. Two half-fixes that
individually look right and are only correct together.

The regression test could not catch it either. It asserted that content reached
the bottom of a 1.5× buffer, and a stretched buffer satisfies that perfectly. It
passed through the entire bug.

**The test now measures what resampling destroys**

| | max neighbour step | strong-gradient pixels |
|---|---|---|
| correct render (native 1440×900 @ scale 1.5) | **147** | **5411** |
| simulated DPI-unaware (960×600 @ 1.0, bilinear ×1.5) | 94 | 1391 |
| threshold | ≥120 | ≥2500 |

Both thresholds fail on the bug and pass on the fix, verified by running the
simulation, not by assuming.

**Scope discipline** — the brief was "do NOT redesign the layout, change colours".
Two files changed (`platform_win32.c`, the test). The regenerated screenshots
differ from the previous release in a single 8×6 region, which is the time-driven
status dot.

**Still unproven**

- Real multi-monitor dragging between displays with different scales. The
  `WM_DPICHANGED` path now sizes its own buffer instead of waiting for a
  `WM_SIZE`, but a mixed-DPI desktop is not reproducible in this harness.
- Whether the user's display is actually scaled at all. If it is 100 %, this bug
  was latent and the blur had another cause -- but the fix is correct either way,
  and the detail test now guards the case that was silently broken.

**Lesson**

Check the composition pipeline before tuning the renderer. Three releases were
spent improving a surface that was being resampled on its way to the screen. The
question to ask first is "does a pixel I write arrive at the display 1:1?" --
everything about crispness is downstream of that answer.

---

## 2025-12-06 · v0.3.8 — "it found it, restarted, and nothing updated"

**Reported as** a sequence, not a screenshot: check for updates found one, the app
said restart, restarting closed the window, the app was reopened by hand, and the
same update was offered again -- twice, with nothing ever changing.

**Root cause: three faults, stacked**

The user-visible symptom ("it closes and nothing happens") was the *last* fault in
the chain, and fixing any one of the first two alone would not have been enough.

1. **The helper installed the archive, not the exe.** It moved the download to
   `Royal.exe.next` (a zip), ran `tar -xf` over it into the install folder, then
   checked `if not exist <dir>\Royal.exe` -- a condition that could never be false,
   because that is the running app. It then moved *the zip* over the live binary.
   `start` failed on a non-exe, the 4s watchdog saw the new process die, and rolled
   back to the build the user was trying to leave. Silent by design: the log was
   the only record.
2. **A staged update was deleted on the next launch.** `updater_init()` cleaned up
   `Royal.exe.next` *before* loading preferences, so restarting destroyed the very
   payload it was about to install. That is why the download had to happen again
   every time.
3. **Failures after the window closes were invisible.** The helper logs to
   `royal-update.log` and nothing reads it, so "it just closed" was all the user
   could observe.

**The fix**

| fault | change |
|---|---|
| wrong file installed | worker unpacks **and verifies** at download time; READY now means a real PE is staged. `tar` removed entirely -- the inflate already in the binary does it |
| stage deleted on boot | `.next` survives startup; only consumed when READY |
| silent failure | startup reads the helper's log and the About card reports it |

`zip_extract_exe()` walks local file headers, inflates the single deflate entry,
and rejects anything that is not a PE. A bare `.exe` asset is accepted too, so
either release shape works. The helper script is down to: wait for exit, back up,
move, relaunch, roll back if it dies.

**Rejected on the way**

- A `CompareFileTime` "is this staler than the running build" guard. It looked
  like a good idea for surviving `.next` files, but a backwards system clock or a
  future mtime would refuse a valid update -- recreating exactly the dead end this
  release removes. Trusting the staging protocol is the safer invariant.
- Believing `CopyFileA(..., FALSE)` was the handover bug. I nearly shipped a
  "fix" for it before reading the header: `bFailIfExists=FALSE` means *overwrite*,
  so the copy was already behaving correctly. Verified instead of assumed.

**Tests**

The failure was in the install step, which cannot run in this harness, so it is
now covered twice:

- `tools/test_zip_extract.sh` extracts a release-shaped archive and asserts the
  bytes are identical, accepts a bare exe, and rejects both junk and a corrupted
  deflate stream. Runs in CI against the exe that ships.
- `check_updater_guards.py` gained four invariants taken directly from these
  bugs: the swap moves the staged exe, no external `tar`, downloads are unpacked
  before READY, and startup does not delete a staged update. Each fails against
  the v0.3.7 source.

**Still unproven**

- The full helper on real Windows: process-exit wait, the swap under a file lock,
  and the rollback watchdog. The harness proves the file logic and the script's
  control flow (no undefined labels, every failure path reaches `:launch`), not
  Windows' behaviour.

**Lesson**

Two releases in a row I fixed the *reported* symptom rather than tracing what the
code actually does with the file. The script "worked" -- it exited 0 and logged
UPDATE OK -- while installing the wrong bytes. Exit codes are not evidence; the
file that lands on disk is. Also: never stage an artifact in a location with a
cleanup step that runs before the consumer.

---

## 2025-12-06 · v0.3.7 — "ik im not crazy", about the nav labels

**Reported as** a crop of the top nav, no annotation needed: "can u see how the text
is low quality/pixelated". A second report after v0.3.5 had already claimed this was
fixed. The user was right, and v0.3.5 had in fact made it worse.

**Root cause**

Not DPI, not brightness, not the wrong font. Arithmetic:

```
Manrope upem          = 2000 units
body size             = 13.5 px
=> 1 device pixel     = 148 units
=> a ~100-unit stem   = 0.68 px
```

A stem narrower than a pixel cannot be drawn as a solid stroke by any rasteriser.
It can only be represented as partial coverage, which is precisely the torn
`-++=` / `-+*=.` fragmentation in the report. A full pixel would need ~20 px of
body text, which is not a UI size — so the fix had to be filtering and size, not
colour.

v0.3.5 raised the text ramp and added stem darkening. Both act on *amplitude*, and
amplitude was never the problem: brightening a fragmented stroke makes the
fragments more visible. That is why a "fix" shipped and the complaint came back.

**The fix**

| lever | change | why |
|---|---|---|
| size | body 13.5 → **15.5** px, heading 15 → 16.5, mono 12 → 13, mono-sm 10.5 → 11.5 | 15.5 px puts a stem at ~0.78 px — the smallest size where a stroke can resolve |
| glyph raster | **3× supersample, box-filter to device px, then darken** | averaging 9 subsamples rebuilds true coverage; the LUT then pushes a coherent stroke darker instead of scattering specks |

Order matters in the second row. Darkening *before* the downsample amplifies the
fragmentation it is supposed to hide.

**What the measurements say**

| | solid share of nav ink | longest continuous run |
|---|---|---|
| before (v0.3.6) | 8 % | — |
| user's capture | 43 % | 16 px |
| after (v0.3.7) | **56 %** | 14 px |

The user's capture is smoother than the old build because their display scaling
resamples the whole buffer; at 1:1 the old build was harsher than the grab. That
asymmetry is why comparing my screenshot to theirs was misleading for two rounds.

**Collateral found while verifying at the new scale**

- Brand lockup had **zero** gap between "ROYAL" and "MACRO SUITE" (ink rows
  34–46 and 47–54, adjacent). Spacing now derives from font metrics.
- Window sizing used logical px at any DPI: a 1440-logical layout drew into a
  1440-*physical* window, filling 63 % of it at 150 %. Now DPI-scaled + clamped.
- `SetProcessDpiAwarenessContext` / `GetDpiForSystem` / `AdjustWindowRectExForDpi`
  are Win10 1703+ exports. Called directly they land in the static import table
  and the loader refuses to start the exe on anything older. Resolved at runtime
  with GDI fallbacks.

**Rejected on the way**

- Whole-frame 4× supersampling: shapes got *softer* (hard-edge count fell, HF
  energy moved the wrong way for the wrong reason). Only glyphs need it; panels
  are already analytically antialiased.
- Reading HF energy as a quality score. It rose after supersampling while the
  envelope got smoother, so it is a proxy at best — pair it with crops.
- "Nudge the row spacing" on the Assistant list. I measured the ink rows and the
  original 19 px step already gave an 8 px gap; the change would have *tightened*
  it to ~3 px. Reverted before committing.

**Still unproven**

- Rendering on a real 150 % panel, as opposed to the Linux harness' simulated
  1.5×. The window-sizing fix is exactly the kind of thing that only shows up
  on hardware.
- Whether 15.5 px body copy is too large on a 1366×768 laptop. Compact mode was
  checked and holds, but the judgement is aesthetic.

**Lesson**

"Crisper" is not a brightness setting. Before tuning the amplitude of a signal,
check that the signal exists — here the stroke was 0.68 px wide and there was
nothing to make crisp. And when a user says they are not crazy, measure their
image instead of trusting that the last release fixed it.

> [!warning] Correction (v0.3.9)
> The DPI bullet above — "window sizing used logical px at any DPI; now
> DPI-scaled" — did not work. The process was never actually DPI-aware, because
> `SetProcessDpiAwarenessContext` was called after the window was created, so
> Windows had already latched the awareness. Scaling the window request on top of
> an already-virtualised size compounded the error rather than fixing it.
> Awareness is declared before any window now; see the v0.3.9 entry. The glyph
> supersampling and body-size work in this release was real and still ships.

---

## 2025-12-06 · v0.3.6 — "Update failed", and no way out of it

**Reported as** a screenshot: `UPDATES / Update failed` in red, the status line
"Updates only apply to the copy in %LOCALAPPDATA%\Royal", the button still
reading "Check for updates", and a hint telling the user to go start a different
file by hand.

**Root cause**

I tracked one fact — "updates are configured" — and needed two. Whether this
*process* is the file updates replace is a separate question, and it decides
everything. Without it:

1. the downloaded copy read `installed=true` from prefs and auto-checked,
2. it downloaded the whole release,
3. it staged it,
4. and only then hit a guard that refused to apply it.

A full download spent to produce a refusal. Worse, the only control on screen
retried the identical path, so the state was terminal. The user was told to go
find a file that — because of the v0.3.4 copy semantics — may have been the
broken one.

**The fix**

`running_managed` is now first-class, set at startup by comparing the running
exe to the managed path:

| situation | before | after |
|---|---|---|
| auto-check | runs, fails late | never starts |
| download | full release fetched | none |
| state label | "Update failed" (red) | "Not in update folder" (neutral) |
| button | "Check for updates" → same error | "Move to update folder" |
| outcome | dead end | copies itself, launches that copy, hands over |

The quit is gated on the managed process actually starting; a failed launch keeps
the window open with an explanation.

**This reverses a v0.3.4 decision, deliberately**

v0.3.4 refused to quit when running an unmanaged copy, because quitting blind was
what bricked the app in v0.3.3. That was right about the *quit* and wrong about
the *rest*: leaving the window open with no working action relocated the dead end
rather than removing it. The quit is safe now precisely because it happens after
the replacement is confirmed, not before.

**Lesson**

A guard that refuses to proceed must also offer the next step. "Refuse and
explain" leaves the user exactly where they were; the error text made that look
like information when it was really a dead end.

---

## 2025-12-06 · v0.3.5 — "the text is still pixelated"

**User report, after the geometry fix shipped**

> "the text is still pixelated"

Correct, and unrelated to the DPI work. Fixing where pixels land does not fix how
glyph coverage is turned into ink. Two faults, both measured.

### The fonts have no hinting at all

The bundled Manrope/Syne/Geist builds carry a `gasp` table (asking for
grid-fitting up to 65535ppem) but **no `fpgm` and no `prep`** — there are no
instructions for any rasteriser to run. So at 13.5px, stb renders the bare
outline with no grid fitting.

### Linear coverage makes small text mush

Measured on our own body string at 13.5px:

| | pixels at >=78% coverage | partial coverage |
|---|---|---|
| raw stb output | 21 | 319 |

94% of the ink is partial coverage, so no stem ever reaches full intensity.
That is precisely what "crunchy" looks like: strokes made of grey fragments.

I tested 4x supersampling with a box filter as the obvious fix. It produced
**13** solid pixels — slightly worse. The outline genuinely is thinner than a
pixel at this size; antialiasing more carefully cannot add missing ink.

The fix is stem darkening, which is what FreeType's light hinting and Skia's
gamma tables do:

```
cov' = cov + 0.55 * cov * (1 - cov)   clipped to 1
then gamma 1.15
```

Same string: 21 -> 58 solid pixels, +26% ink, no visible bolding. Gamma alone
accounted for almost none of that (21 -> 20); the darkening term is the fix.

### The colour ramp was below the legibility floor

| tone | before | contrast | after | contrast |
|---|---|---|---|---|
| primary | #f6f3ea | 16.5:1 | unchanged | 16.5:1 |
| secondary | #beb8a8 | 9.3:1 | #c6c0b0 | 10.1:1 |
| muted | #8a8578 | 5.0:1 | #a8a292 | 7.2:1 |
| faint | #5f5b52 | **2.7:1** | #8a8576 | 5.0:1 |

`faint` at 2.7:1 is far under the 4.5:1 floor for body text. Any 13.5px label
using it was unreadable no matter how good the rasterisation got.

### What pins it now

`tools/check_contrast.py` computes the WCAG ratios of all four text tones against
the panel background and asserts the darkening lookup still exists in the glyph
path. Against the previous palette it reports `faint ... 2.71:1 FAIL`.

**Lesson**

Both defects were invisible to every check this project had, because none of them
asked "can a person read this". Screenshots at 100% zoom flatter small text; the
histograms did not.

> [!warning] Superseded in part by v0.3.7
> The coverage-ramp work above is still correct and still ships. But the conclusion
> *"antialiasing more carefully cannot add missing ink"* was wrong, and it cost a
> release. The 4× test failed because it supersampled the **whole frame** and then
> darkened **before** downsampling — which amplifies fragmentation instead of
> averaging it away. Glyph-only 3× supersampling, filtered down *before* the LUT,
> does reconnect the strokes. More importantly, no amount of filtering fixes a
> 0.68 px stem: the honest fix was to raise the body size to 15.5 px. Darkening a
> sub-pixel stroke is treating the symptom.

---

## 2025-12-06 · v0.3.4 — "check for updates" killed the app

**User report**

> "check for updates is broken i clicked it and then it closed the app and didnt opne
> again so i went and opened it manually but it closes after 1s"

A self-updater turned a shipping product into one that could not start. Three
independent faults, each individually survivable, combined into an unrecoverable
state.

**Fault 1 — it quit without proving the relaunch worked**

Clicking any update control while running the downloaded exe copied Royal into
`%LOCALAPPDATA%\Royal`, launched that copy, and posted a quit message on the very
next statement. Nothing checked that the managed copy had actually started. If
copying half-worked, the window closed and nothing replaced it.

**Fault 2 — the swap was ordered backwards**

The helper script did this:

```bat
tar -xf download.zip -C install_dir      REM unpacks straight over Royal.exe
move /y download download.next           REM at this point Royal.exe is already gone
```

The zip is unpacked **into the live install directory**, so `tar` overwrites
`Royal.exe` while it is still the only good copy. The PE check existed but ran
*after* the overwrite, and `.old` was only created later still. A truncated
download, a redirected HTML error page, or an interrupted extraction leaves a
corrupt exe and no backup. Then the script deleted itself regardless of outcome,
so the damage was permanent and invisible.

**Fault 3 — the script was one 33-argument `fprintf`**

Ordering mistakes there are invisible on inspection and produce a helper that
moves the wrong file. It is now a sequence of `fprintf` calls, one substitution
each.

**The fix**

- Installing from an unmanaged location copies, reports where the managed copy
  lives, and **stays open**. Quitting is gated on the helper genuinely launching.
- The helper stages to `Royal.exe.next`, refuses to continue unless unpacking
  produced an exe over 100 KB, moves the current build to `.old` only after that
  verification, logs each step, restores the backup on any late failure, and
  rolls back automatically if the new build exits within four seconds.
- Startup deletes stale `royal-update.cmd` / `.next` / `.bad` files so a
  half-finished swap cannot keep breaking launch.

**Why it shipped broken at all**

`src/updater.c` is `#ifdef _WIN32`; the Linux harness never compiles it, and none
of these are compile errors anyway. `tools/check_updater_guards.py` now asserts
the structural invariants statically and runs in CI and in `tools/screenshot.sh`.
Against the old updater it reports six failures.

**What is still unproven**

The new helper has not been executed on Windows. It is validated by reading the
generated batch file, checking its control flow, and static guards — not by a
real end-to-end update. That is a weaker standard than the rest of this project.

---

## 2025-12-06 · v0.3.3 — "everything so low quality and pixelated"

**User report**

> "why is everything so low quality and pixelated, can u see it? or is it just my pc"

It was not their PC. Four separate defects were stacking up, and only one of them
was visible at 100% DPI on a Linux screenshot.

### 1. The renderer mixed logical and physical pixels (the big one)

Layout is authored in **logical** pixels. `main.c` correctly opened the window as
`rect(0, 0, fb.width / fb.scale, fb.height / fb.scale)`. But `draw_rect` and
friends never multiplied by `ctx->scale` — they treated logical coordinates as
device pixels — while `draw_textn` *did* scale glyphs by `raster_px = px_size *
scale`. Two spaces in one renderer.

At 100% DPI both are 1.0, so every screenshot looked fine. On a scaled Windows
display — 125%/150% is the default on most laptops — the entire UI drew at 1×
inside a 1.5× buffer: content collapsed into the top-left third of the window,
boxes and glyphs disagreed, and text overlapped itself. That is the "low quality,
pixelated" the user was looking at.

**Fix**: all primitives convert logical → device exactly once, at rasterisation
(`sc(ctx)`). The clip stack is stored in device pixels. Text converts its origin
and advances in device space, then returns a logical width.

**How it is proven now**: `interaction_test_linux.c` renders the shell into a
1.5× framebuffer and asserts ink reaches the bottom of the window. Reverting the
conversion makes that assertion fail — verified by running it both ways.

### 2. Text was double-scaled and smeared

`draw_textn` rasterised glyphs at `raster_px`, then laid them out with
`gx0 / raster_px * px_size` — a second scale — and approximated subpixel
positioning by spilling half the coverage into the neighbouring pixel (`fx*0.5f`).
Every glyph was landed on a fractional offset and blurred by a hack.

**Fix**: lay out in device space, snap the origin to whole pixels, drop the spill.
stb already antialiased the outline at that size; grid-snapping keeps that
coverage instead of resampling it.

### 3. Banding in the ambient bloom

The old bloom was 26 stacked low-alpha rounded rects. On this palette their alphas
quantise to 5–9 distinct values, which rendered as visible concentric bands and a
hard seam across the backdrop. It was also so faint (alpha 18) that it mostly
quantised away to nothing.

**Fix**: per-pixel quadratic radial falloff, with a Bayer dither that is scaled by
the *local gradient* and capped below the alpha being quantised. Both caps matter:
a constant amplitude put 4×4 grain on the flat rim, and an uncapped amplitude
turned a smooth alpha of ~3 into a visible checkerboard.

### 4. The hero rings were a dashed chain

`draw_arc_ring` chained 2.5° capsule line segments. Each segment clamped at its
ends, so every joint left a dash, and overlapping ends double-blended into beads.

**Fix**: per-pixel distance-to-circle with an angular window — one continuous,
correctly antialiased stroke.

**What is still unproven**

The user's actual display scaling is unknown. The 150% path is now correct in the
headless harness, but nobody has yet run the Windows binary on a scaled monitor.

---

## 2025-12-06 · v0.3.2 — nothing was clickable

**User report**

> "i cant click on anything or any other tab like about etc"

**Root cause**

`UiCtx` was constructed fresh with `{0}` by every panel on every frame, and it
carried the `pressed` flag that records "the mouse went down on this widget". The
click rule was:

```c
if (hov && !g_input.mouse_down && c->pressed) clicked = true;   // never fired
if (hov && g_input.mouse_down) c->pressed = true;               // reset next frame
if (!g_input.mouse_down) c->pressed = false;
```

`c->pressed` was zeroed before the release frame could read it, so `clicked` was
**always false**. Hover worked, because that only reads the live mouse position —
which is exactly why the screenshots looked perfect. Every button, tab, toggle and
slider in the app was inert.

**Why the tests missed it**

The screenshot harness renders one frame with `mouse_down = false`. A still image
cannot express "press, then release". The visual review process was structurally
incapable of catching this bug.

**The fix**

Press memory moved out of the per-frame struct into a persistent slot registry keyed
by widget id:

```c
UiSlot *ui_begin_interact(UiCtx *c, int id, Rect r, bool *hovered, bool *held);
```

One rule for every widget: the press must start inside the widget and the release
must also be inside it. `g_input.pressed` guarantees only the topmost widget takes a
press, so overlapping elements cannot both fire.

Widget ids come from `UI_ID()` (`__LINE__`-derived) for widgets drawn once per frame,
and `UI_ID_AT(seed)` inside loops — a `__LINE__` id inside a loop would collapse all
iterations into one slot.

**The regression test**

`src/interaction_test_linux.c` drives the real shell frame by frame through a
simulated mouse: press, hold, release, with clicks landing on nav tabs, the About and
Manual icons, a toggle (located by scanning for the gold track rather than hardcoding
coordinates), empty space, and a drag that starts outside a widget.

Proven to work: reintroducing the old code makes **7 of 11 assertions fail**;
the fixed code passes all 11. It now runs in CI as the `interaction` job.

**Lesson**

> [!warning] A screenshot cannot verify interactivity.
> Any claim that "the UI works" needs a test that presses something and checks the
> resulting state. Rendering and responding are different properties and one test
> cannot cover both.

---

## 2025-12-06 · v0.3.0 — leftovers, versions and a self-updater

**User feedback**

> "i never told u to add the dragon, also can u upate it on github so it doesnt say
> 0.1.0 but actually update that number and also can u make it so when u push a new
> update on github it auto downloads and updates the app so i dont have to re
> download 500 times"

**What was wrong**

1. **The dragon was invented.** It appeared in the hero and on About, and it was
   baked into the binary as a 235 KB compressed image. It was never asked for, and
   it was the single largest asset in the exe. Removed entirely — the hero and About
   now use rings, a ghosted wordmark and light. The exe went from 1003 KB to 778 KB.
2. **The version was a lie in four places.** `royal.rc` said 0.1.0.0, the About card
   said `0.1.0-foundation`, the hero chip said `0.2`, and the release tag said
   `preview`. Four independent literals, all wrong. Now `VERSION` is the only
   place a number lives and everything else is generated from it.
3. **Every update was a manual download.** Fixed with an in-app updater.

**What changed**

- `VERSION` + `tools/gen_version.py` → `src/version.h` and the Windows VERSIONINFO
  block. CI runs it before compiling, so a pushed `VERSION` bump publishes the
  matching release tag.
- `src/updater.c`: GitHub releases API over WinHTTP on a worker thread; accepts only
  `X.Y.Z`-shaped tags with a real asset; downloads beside the running exe; swaps via
  a generated helper script. Opt-in, no elevation.
- CI publishes versioned releases carrying both the zip and a bare `Royal.exe`.

**Bugs caught before shipping**

| Bug | Caught by | Fix |
| --- | --- | --- |
| Parser picked the `preview` tag (no dots check) | unit test on realistic payload | require `X.Y.Z` shape; skip non-version tags |
| `.ZIP` uppercase extension missed | unit test | case-insensitive extension match |
| Asset scan could steal a neighbouring release's URL | bounding each release block | block-scoped scan |
| Bare exe uploaded as `Royal.exe.direct` | inspecting the live release | `gh path#label` renames the label, not the file — stage it as `release/Royal.exe` |

That last one is worth remembering: the updater matches on the asset **filename**, so
an upload that "looks right" in `gh release view` can still be invisible to it.

**Verified**

Parser and version-compare unit-tested on the host, then run against the real
`releases` payload: selects `v0.3.0`, sees both assets, and correctly reports the
running 0.3.0 as up to date.

**Still unproven**

- The swap has not been exercised by a real second version yet — it needs 0.3.1 to
  confirm end to end.
- No code signing, so SmartScreen will warn on first run. Add Authenticode before
  distributing outside this repo.

---

## 2025-12-06 · v0.2.0 build pass — what the renderer actually did wrong

Written after rendering all nine screens headlessly and reviewing each one. These are
implementation traps, not taste calls. Read this before touching layout code.

### Bugs found and fixed

| Symptom | Cause | Fix |
| --- | --- | --- |
| A hovered macro row rendered as a **solid white bar** | `color_a(rgba(255,255,255,8), 255)` overwrote alpha 8 with 255 | pass the intended alpha once; never re-alpha a colour that already carries one |
| Hero paragraph painted **under** the buttons | button Y came from a hardcoded offset, not measured text height | anchor buttons to the pane bottom, then draw the paragraph only if it clears them |
| Hero buttons **clipped by the pane edge** | a clamp pushed them past the hero's bottom | keep a `min_by` derived from measured text and size the hero first |
| Stat sparklines **ran through the hint line** | chart drawn at a fixed `bottom − 44` regardless of card height | chart gets the strip below `top + 86`; skipped entirely if under 14px |
| Macro list left **300px of dead space** | fixed row height plus a fixed cap | rows grow to fill the pane, clamped 62–96px |
| Assistant had a **void** before the footer | cards capped at 96px, leftover unused | cards cap at 92px; the remainder becomes a summary strip |
| Controls / Diagnostics became **giant empty boxes** | "fill all remaining height" applied uncritically | cap them at ~126–130px and give the surplus to the content cards |
| Compact overview **overflowed the window** | hero + stats + bottom row summed past the pane | hard vertical budget: hero first, bottom row takes the remainder, omitted below 112px |

### The lesson

Four separate bugs came from the same mistake: **laying out by guessed offsets
instead of measured boxes**. Every fix above is the same fix — measure the text, budget
space from the bottom of the pane upward, and let optional elements drop out when they
cannot fit.

> [!warning] Never write "fill the remaining height" without an upper bound.
> It produces a pane with one line of text floating in 400px of nothing. Cap it and
> redistribute, or fill the remainder with real content.

### Colour bug worth remembering

`Color` carries alpha. `color_a(x, 255)` does not mean "make opaque" — it means "make
**solid**", and it silently destroys any translucency set a moment earlier. One call
like that turned a glass row into a white slab.

### Verified

All seven screens render correctly at 1440×900 and 1024×700. Screenshots in
`docs/screenshots/` are generated from the real panels, not mockups.

---

## 2025-12-06 · v0.1.0 → v0.2.0 — "graphite was never requested"

**User feedback**

> "why did you use the same style as the royal website i never asked you to… i want it
> to look something like the second image, secondary base color i want it to be yellow
> its not called royal for no reason… liquid glass scheme."

**What was wrong**

1. The `0.1.0` theme was neutral graphite with a silver accent. It carried over the
   old consumer-site palette without being asked for. No brand, no hierarchy, and the
   accent was literally greyscale — nothing on screen said "press me".
2. Flat opaque cards on a flat opaque background. Zero depth, so the glass idea could
   never have worked.
3. Structure was a left sidebar rail. The reference uses a top pill nav, which is what
   lets the whole window read as one sheet.

**What changed**

- Palette rebuilt around gold `#f2c14e` on violet-black `#08070b`.
- Ambient bloom (gold key light + cool counter-blob) drawn behind every screen.
- `draw_glass_pane()`: tint → **top-edge highlight** → border → wide soft shadow.
- Radii raised: `sm` 8, `md` 12, `lg` 18, `xl` 24.
- Nav moved from left rail to a floating top bar with a gold active pill.
- Added sparkline, bar-row, arc-ring and bloom primitives to `draw.c`.
- `ui_stat_card` rebuilt to the reference's label / value / hint / micro-chart shape.

**Still unproven**

- `text_faint` readability on glass at 100 % DPI on cheap laptop panels.
- Whether the gold bloom reads at all on low-contrast displays (it is very low alpha).
- Real mouse-hover feel — the harness renders a single frame with no input.

**Lesson**

Do not import a palette from an unrelated project because it is "already there".
A neutral default reads as an unfinished decision.

---

## 2025-12-06 · pre-0.2.0 — baselines

Reference shot of the graphite build archived at `assets/royal-before-graphite.png`.
Kept only so the difference is auditable; there is nothing in it worth restoring.
