// =============================================================================
// UI system: update and draw all widgets
//
// Widgets are the game's menu pieces (text boxes, lists, buttons...). The
// WidgetHandler (WHANDLE) owns all widgets that are on screen. Once per frame
// the game modes call tick_and_render_widgets(): it prepares the display
// list for 2D drawing, lets every widget update itself, then draws them all
// over the whole screen.
//
// Used by: game.cpp, gametrek.cpp, dialogmode.cpp, contPakInit.cpp, CombatGui.cpp
//
// ROM: 0x509E0-0x50AB0 (Rev 1); yaml name "CheckResolutionDelay"
// =============================================================================
// BUILD: CheckResolutionDelay 509e0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"

// Update and draw every widget for this frame. Returns the new end of the
// display list `g`.
Gfx* tick_and_render_widgets(Gfx* g) {
    RSPFUNC6(g);                                     // set up 2D drawing
    WHANDLE->Tick(gGlobals.delta);                   // let widgets update (time since last frame)
    return WHANDLE->Render(g, FULL_SCREENSPACE);     // draw them over the whole screen
}
