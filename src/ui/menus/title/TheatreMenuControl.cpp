// =============================================================================
// UI menus: the theatre menu's button functions
//
// The controller button functions of the "Theatre" page (TheatreMenu, see
// TheatreMenu.cpp): the arrows move through the list of cinematics, A plays
// the highlighted one if it is unlocked, B and Start close the page.
// (A file of its own in the ROM: 12 bytes of padding after
// TheatreMenu::GetNumber start it on a 16-byte boundary.)
//
// Used by: TheatreMenu (it sets these as its button functions), and the
// cinematic list entries (choose_cinematic).
//
// ROM: 0x454A0-0x456B0 (Rev 1); yaml name "theatreMenuControl"
// =============================================================================
// BUILD: theatreMenuControl 454a0

#include "globals.h"
#include "ui/widgets/theatreMenu.h"
#include "ui/widgets/JournalWidget.h"
#include "ui/widgets/optionsMenu.h"
#include "game/eventFlag.h"
#include "world/ZoneEngine.h"

// The cinematics that can be replayed, with the event flag that unlocks each
// (ended by a 0 flag; its data is still in the ROM's data block).
extern theatreFlag gTheatreFlags[];

// The theatre menu's own data (w1 is the theatre menu).
#define TheatreWSub ((TMSub*)w1->substruct)

// Left: pass it on to the list.
BaseWidget* TheatreMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1) {
    return TheatreWSub->scroll->LeftFunc();
}

// Right: pass it on to the list.
BaseWidget* TheatreMenu_RightFunc(BaseWidget* w0, BaseWidget* w1) {
    return TheatreWSub->scroll->RightFunc();
}

// Up: pass it on to the list.
BaseWidget* TheatreMenu_UpFunc(BaseWidget* w0, BaseWidget* w1) {
    return TheatreWSub->scroll->UpFunc();
}

// Down: pass it on to the list.
BaseWidget* TheatreMenu_DownFunc(BaseWidget* w0, BaseWidget* w1) {
    return TheatreWSub->scroll->DownFunc();
}

// B: close the menu.
BaseWidget* TheatreMenu_BFunc(BaseWidget* w0, BaseWidget* w1) {
    w1->varU16 = 0;
    return w1;
}

// A: choose the highlighted cinematic (if it is unlocked).
BaseWidget* TheatreMenu_AFunc(BaseWidget* w0, BaseWidget* w1) {
    BaseWidget* entry = TheatreWSub->scroll->AFunc();
    if (entry->AFunc()) {
        entry->varU16 = 2;
        return entry;
    }
    return NULL;
}

// Play the cinematic whose flag is in the entry's varU16.
BaseWidget* choose_cinematic(BaseWidget* w0, BaseWidget* w1) {
    u16 flag = w1->varU16;
    for (u16 i = 0; gTheatreFlags[i].flag != 0; i++) {
        if (gTheatreFlags[i].flag == flag) {
            gGlobals.pause.cinematicReplay = true;
            Cinematic::Load(gTheatreFlags[i].cinematic, CSwitch_CineDat, GameStateA_9);
            gZoneAudioReload = 1;
            return w1;
        }
    }
    return w1;
}

// Start: like B.
BaseWidget* TheatreMenu_StartFunc(BaseWidget* w0, BaseWidget* w1) {
    return w1->BFunc();
}
