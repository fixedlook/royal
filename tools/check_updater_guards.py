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
    ("running_managed is tracked as its own state",
     "g_updater.running_managed = _stricmp"),
    ("an unmanaged copy never auto-checks",
     "g_updater.installed && !g_updater.running_managed"),
    ("an unmanaged copy never auto-applies",
     "g_updater.auto_apply && g_updater.running_managed"),
    ("unmanaged install hands over to the managed copy",
     'ShellExecuteA(NULL, "open", managed'),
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

    # The install branch may quit, but only as a handover: the managed copy has
    # to have been launched successfully first. Quitting before that check is
    # what left the user with no window and no replacement.
    start = src.index("bool updater_install_or_check")
    end = src.index("void updater_check_async")
    branch = src[start:end]
    launch = branch.find('ShellExecuteA(NULL, "open", managed')
    quit_at = branch.find("PostQuitMessage")
    ordering_ok = launch >= 0 and quit_at > launch
    print(f"{'handover quits only after the managed copy starts':<52} "
          f"{'ok' if ordering_ok else 'FAIL'}")
    ok &= ordering_ok

    # A failed launch must not quit.
    guard_ok = "if ((INT_PTR)r <= 32)" in branch
    print(f"{'failed handover keeps the window open':<52} "
          f"{'ok' if guard_ok else 'FAIL'}")
    ok &= guard_ok

    print("\nupdater guards ok" if ok else "\nUPDATER GUARD FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
