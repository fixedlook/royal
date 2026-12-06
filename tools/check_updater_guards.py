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
    # Any early bail-out in the helper must jump to :launch, which is where the
    # current build is already in place -- so the app still opens.
    ("late failure leaves a launchable build",
     "goto launch"),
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

    # The swap script must move the *staged exe* into place, never the raw
    # download, and must never unpack an archive by shelling out. v0.3.7 moved
    # the zip itself over the live binary and then had the size check approve
    # the old file that was still sitting there, so "restart" closed the app and
    # changed nothing.
    inst = src[src.index("static void install_staged(bool relaunch) {"):]
    inst = inst[:inst.index("void updater_apply_and_relaunch(void) {")]
    moves_staged = ('fprintf(f, "move /y \\"%s\\" \\"%s\\" >nul 2>&1\\r\\n", staged_exe, self);'
                    in inst)
    print(f"{'swap moves the staged exe, not the download':<52} "
          f"{'ok' if moves_staged else 'FAIL'}")
    ok &= moves_staged

    # Strip comments first: the explanation of the old bug mentions tar.
    import re as _re
    inst_code = _re.sub(r"//[^\n]*", "", inst)
    no_tar = "tar -x" not in inst_code
    print(f"{'no external tar dependency in the helper':<52} "
          f"{'ok' if no_tar else 'FAIL'}")
    ok &= no_tar

    extracts = "zip_extract_exe(raw, stage" in src
    print(f"{'downloads are unpacked and verified before READY':<52} "
          f"{'ok' if extracts else 'FAIL'}")
    ok &= extracts

    # A staged build must survive startup, otherwise "restart" cannot work on
    # the next launch.
    init = src[src.index("void updater_init(void) {"):]
    init = init[:init.index("void updater_set_auto_apply")]
    keeps_stage = 'snprintf(junk, sizeof(junk), "%s\\\\Royal.exe.next", dir);\n        DeleteFileA(junk);' not in init
    print(f"{'startup does not delete a staged update':<52} "
          f"{'ok' if keeps_stage else 'FAIL'}")
    ok &= keeps_stage

    print("\nupdater guards ok" if ok else "\nUPDATER GUARD FAILURES")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
