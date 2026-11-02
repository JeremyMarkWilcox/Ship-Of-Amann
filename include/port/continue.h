// PORT: Continue on the title (stage S10, Jeremy 2026-11-01: "we could add a continue button when you open the
// game"; "the newest save"). The title's start menu opens with "Continue" when either pak (the player's or the
// autosaves', port/contpak.h) holds a save; it loads the newest one at once, as the Load page does with a save chosen.
// Newest: the save's own timestamp (port/save_layout.h Port_SaveStampWrite, every save since S10). Saves without one
// (made before S10) count as older than any stamped save; among them the newest autosave (the ring's order), then the
// player's save with the most play time. A save whose checksum fails is passed over.
#pragma once

#include "typedefs.h"

struct Port_ContinuePick {
    bool found;
    int pak;          // PORT_PAK_NORMAL or PORT_PAK_AUTO
    u8 note;          // the pak's note (0-15)
    u64 stamp;        // 0: made before S10
    int playTime;
    char name[20];
};

// Look through both paks (leaves the player's pak selected). Logs the pick when `log`.
Port_ContinuePick Port_ContinueFind(bool log);
bool Port_ContinueAvailable();   // a save to continue (the start menu's entry is shown)
bool Port_ContinueLoad();        // read the pick and load it (the title then fades out into it); false if none
int Port_ContinueScriptValue();  // scripts' `continue`: 0 none, else pak * 100 + note + 1
