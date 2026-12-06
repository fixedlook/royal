#include "data.h"

// Demo library. All placeholder data, replaced by real storage in the next pass.
const Macro g_demo_macros[] = {
    { "Pet Simulator — Auto Hatch",    MACRO_KIND_SIMULATOR,     142, 48.2f,  "F6", "2h ago",  true  },
    { "Tower Defense — Wave Loop",     MACRO_KIND_TOWER_DEFENSE, 308, 186.4f, "F7", "5h ago",  true  },
    { "Raid Retry — Dungeon Floor 7",  MACRO_KIND_RAID,           76, 92.7f,  "F8", "yesterday", true },
    { "Simulator — Daily Quest Chain", MACRO_KIND_SIMULATOR,      98, 64.5f,  "F9", "yesterday", false },
    { "TD — Nightmare Solo Practice",  MACRO_KIND_TOWER_DEFENSE, 254, 210.9f, "F10", "3d ago",  false },
};
const int g_demo_macro_count = (int)(sizeof(g_demo_macros) / sizeof(g_demo_macros[0]));

const char *const g_activity_lines[] = {
    "Wave loop completed three runs without a dropped input",
    "Recording cleaned: 14 clicks collapsed into a 2-step pause",
    "Helper suggested a safer retry delay after a death at wave 38",
    "Session paused because the game window lost focus",
};
const char *const g_activity_meta[] = {
    "18 min ago · Tower Defense",
    "1 h ago · Recorder",
    "3 h ago · Assistant",
    "4 h ago · Runtime",
};
const int g_activity_count = 4;
