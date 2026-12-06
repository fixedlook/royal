#!/usr/bin/env python3
"""Static guard check for the self-updater.

v0.3.3 shipped an updater that quit the app on the first "Check for updates"
click, then left a broken binary behind, so every later launch exited after a
second. Both failures were ordering/permission mistakes that no compiler
catches, and the Windows path cannot run in the Linux test harness.

So this checks the structural invariants in the real source instead:
  * the swap helper only runs when an update is actually staged
  * the helper only ever replaces the managed copy in %LOCALAPPDATA%
  * the app only quits when the helper has genuinely launched
  * installing from an unmanaged location never quits the running window
  * the helper keeps a .old backup before touching the live binary
"""
import sys
import pathlib

SRC = pathlib.Path(__file__).resolve().parent.parent / "src" / "updater.c"

CHECKS = [
    ("install_staged refuses with nothing staged",
     "if (g_updater.state != UPDATE_READY || !g_job.file[0]) return;"),
    ("install_staged refuses to touch an unmanaged copy",
     '_stricmp(self, managed) != 0'),
    ("relaunch only after the helper actually launched",
     "if (ShellExecuteExA(&se)) {"),
    ("quit is gated on the relaunch argument",
     "if (relaunch) PostQuitMessage(0);"),
    ("unmanaged install reports back instead of quitting",
     "g_updater.needs_relaunch = true;"),
    ("previous build is kept as a backup",
     "could not back up the current build"),
    ("late failure restores the backup",
     "STAGE FAILED"),
    ("a build that dies is rolled back",
     "ROLLBACK"),
]


def main() -> int:
    if not SRC.exists():
        print(f"missing {SRC}")
        return 1
    src = SRC.read_text(encoding="utf-8", errors="replace")

    ok = True
    for name, needle in CHECKS:
        hit = needle in src
        print(f"{name:<52} {'ok' if hit else 'FAIL'}")
        ok &= hit

    # The specific regression: quitting inside the unmanaged install branch.
    start = src.index("bool updater_install_or_check")
    end = src.index("void updater_check_async")
    branch = src[start:end]
    bad = "PostQuitMessage" in branch or "ShellExecuteA" in branch
    print(f"{'install path never quits the running window':<52} "
          f"{'ok' if not bad else 'FAIL'}")
    ok &= not bad

    print("\nupdater guards ok" if ok else "\nUPDATER GUARD FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
