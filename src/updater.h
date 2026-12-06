// Royal — self-update.
//
// Royal ships as a single exe, so updating is: fetch the manifest, compare the
// remote version with the running one, download the new exe beside the current
// one, then hand off to a tiny helper script that waits for this process to exit,
// swaps the file and relaunches.
//
// Nothing is installed until the user opts in, nothing runs elevated, and the old
// binary is kept as Royal.exe.old so a bad update can be reverted by hand.
#ifndef ROYAL_UPDATER_H
#define ROYAL_UPDATER_H

#include "royal.h"

typedef enum {
    UPDATE_IDLE = 0,     // feature off / not installed yet
    UPDATE_CHECKING,
    UPDATE_UP_TO_DATE,
    UPDATE_AVAILABLE,
    UPDATE_DOWNLOADING,
    UPDATE_READY,        // staged, will apply on restart
    UPDATE_FAILED,
} UpdateState;

typedef struct {
    bool installed;          // registered itself under %LOCALAPPDATA% and opted in
    bool auto_apply;         // install downloaded updates without asking
    int  interval_hours;     // how often to re-check while running
    float since_check;       // seconds since the last check
    UpdateState state;
    char latest_version[32];
    char notes[160];
    float progress;          // 0..1 while downloading
    char status[192];        // human-readable line for the UI
    bool relaunch_pending;   // reserved
    bool needs_relaunch;     // installed while running an unmanaged copy: the user
                             // should start Royal from %LOCALAPPDATA%\Royal
} Updater;

extern Updater g_updater;

void updater_init(void);          // read preferences, decide whether to check
void updater_set_auto_apply(bool on);
void updater_set_interval(int hours);
// Called on quit: if an update is staged and auto-apply is on, install it so the
// next launch is the new version. Does not relaunch.
void updater_apply_on_exit(void);
void updater_shutdown(void);
bool updater_install_or_check(void);  // "Install" / "Check now" button
void updater_check_async(void);       // safe to call every frame; no-ops if busy
void updater_tick(void);              // pump the worker thread result
void updater_apply_and_relaunch(void); // write helper script, spawn, quit
const char *updater_state_label(void);

#endif
