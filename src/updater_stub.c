// Royal — self-update stub for non-Windows builds (the Linux shot harness).
// The real implementation is src/updater.c and only compiles with _WIN32.
#ifndef _WIN32

#include "updater.h"
#include <string.h>

Updater g_updater;

void updater_init(void) { memset(&g_updater, 0, sizeof(g_updater)); g_updater.state = UPDATE_IDLE; }
void updater_shutdown(void) {}
bool updater_install_or_check(void) { return false; }
void updater_check_async(void) {}
void updater_set_auto_apply(bool on) { (void)on; }
void updater_set_interval(int hours) { (void)hours; }
void updater_apply_on_exit(void) {}
void updater_tick(void) {}
void updater_apply_and_relaunch(void) {}
const char *updater_state_label(void) { return "Updates off"; }

#endif
