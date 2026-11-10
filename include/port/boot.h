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
    int pauseSection;   // the pause menu's page (0 options, 1 party, 2 calendar), -1 without the menu (A5 G8)
    int optionsPage;    // the options page's sub-page (0 the list, 1 settings, 2 theatre, 3 Controller Pak), -1 if none
    int widgets;        // widgets open in the widget handler (a popup adds one)
    int combatState;    // in a fight (game state 2): gGlobals.combatBytes[0] (1: the player's fighter can move and act);
                        // -1 otherwise
    bool walking;       // walking on a map (game state 1, with a player): the next four are set (A5 G8)
    float playerX, playerZ;   // the player's position on the whole map
    int map, cellX, cellY;    // the map and the player's cell (gameVars.mapDatA, mapShort1/2; stage T4), -1 off a map
    float cellPosX, cellPosZ; // the player's position within the cell
    float cameraX, cameraZ;   // the way the camera looks, on the ground (unit length): the stick's "up"
    int musicVolume;    // the options' volumes, 0-100 (gGlobals.VolBGM, VolSFX x 100, rounded; A6 S5)
    int effectsVolume;
    int filter2D;       // the 2D filter setting (port/image2d.h: 0 smooth, 1 sharp, 2 crisp; stage G)
    int picture;        // the picture's shape (port/picture.h: 0 4:3, 1 wide; stage H)
    u32 buttons;    // port 1's buttons at the controller thread's last read (the game's bits, with ANA_* for the stick)
    int pauseTint;  // the paused picture's tint (gGlobals.pause.screenshotTint.R: 255 bright, 128 dimmed; the frame log)
    float brightness;   // the screen fade's brightness (gGlobals.brightness, 0 black to 1) and mode (screenFadeMode)
    int fadeMode;
    int trekState;      // the trek's state (playerCharStruct.gameStateB), the pause menu's (pause.pauseMenuState)
    int pauseMenuState;
};
void Port_GetGameStatus(Port_GameStatus* status);
// Skip the splash screens (the Expansion Pak note, the copyright, the N64, THQ and H2O logos) and go straight to the
// title: a developer's convenience (CVar gAmannSkipSplash, --skip-splash; the F2 panel). Off by default; scripts
// leave it off (their timing and sound dumps include the splash).
void Port_SetSkipSplash(bool skip);
bool Port_SkipSplash();
