// PORT: starting the game on PC (stage A4 M2). Code: src/engine/Boot.cpp.
//
// main.cpp loads the ROM, fills the data block, starts libultraship (the window and the controllers), then
// calls bootproc once: it runs the init thread, which sets everything up and starts the game's threads (each
// runs its set-up at once; see port/threads.h) and returns. After that, each frame is one retrace of the game's
// scheduler: Port_SchedRetrace(Port_GameScheduler()).

#pragma once

#include "port/sched.h"

void bootproc(void);              // the ROM's entry thread
OSSched* Port_GameScheduler(void);  // the scheduler the boot made (gBoot.sched)
bool Port_GameBooted(void);         // true once the init thread has finished

// A few numbers for the progress lines in the port's log.
struct Port_GameStatus {
    int appState;   // gGlobals.appstate: 5 region check, 3 Controller Pak check, 4 no controller, 0 title, 1 game, 2 pak menus
    int gameState;  // gGlobals.gameStateA, inside app state 1: 15 the title (fly-through, menu), 1 walking, 2 combat,
                    // 3 pause, 12 dialogue, 14 cinematic, 17 Controller Pak menus, 19 credits
    int titleMenu;  // the title menu's state (IntroMenuStates: 0 "press Start", 1 the start menu, 2 name entry,
                    // 3 load menu, 4 options, 6 new game chosen, 11 load game chosen), -1 without the menu
    float delta;    // gGlobals.delta: game ticks this frame (one per controller read)
    u32 ticker;     // gGlobals.ticker (counts frames the app built and finished)
    u32 heapUsed;   // the game heap, in bytes
    u32 heapFree;
    u32 buttons;    // port 1's buttons at the controller thread's last read (the game's bits, with ANA_* for the stick)
};
void Port_GetGameStatus(Port_GameStatus* status);
