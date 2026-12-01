// PORT: the controls pop-up (stage S11, Jeremy 2026-11-01: "a UI pop up ... to show the controls on each screen",
// "with the pop up controls people can see how if they get confused"). The pad's View button or the keyboard's Tab
// opens a panel listing the current screen's controls (the map, a battle, the pause menu, a shop, a trainer, a
// conversation, a cinematic, the title); the same button again or B closes it. While it is open the game gets no
// input (it keeps running: a battle is turn based). The keys shown are the player's own bindings (the Controls
// page's, port/pad.h), the pad's names or the keyboard's by the device last used. The N64's button word has no free
// bit, so View and Tab are read by the program (port/main.cpp), not mapped. Drawn over every screen from
// N64Print::Draw, which every game state calls at the end of its frame (the shipped game's debug text: nothing).
#pragma once

#include "typedefs.h"
#include "libultraship/libultra/gbi.h"

enum Port_ControlsPage {
    PORT_CONTROLS_CLOSED = -1,
    PORT_CONTROLS_TITLE = 0,
    PORT_CONTROLS_MAP,
    PORT_CONTROLS_BATTLE,
    PORT_CONTROLS_PAUSE,
    PORT_CONTROLS_SHOP,
    PORT_CONTROLS_TRAINER,
    PORT_CONTROLS_CONVERSATION,
    PORT_CONTROLS_CINEMATIC,
    PORT_CONTROLS_PAGES
};

// The program, each frame: View or Tab held now; `device` 0 the keyboard was used this frame, 1 the pad, -1 neither.
void Port_ControlsInput(bool viewHeld, int device);
void Port_ControlsToggle();                  // (a press of View or Tab; scripts' `controls`)
void Port_ControlsSetDevice(int device);     // 0 keyboard labels, 1 pad labels
int Port_ControlsDevice();                   // (U50, Q61) the device used last: 0 the keyboard, 1 the pad
// (U83, Jeremy 2026-12-01: "Maybe we should create a text for now that says it is connecting") a pad connecting or
// going: port/main.cpp tells it; for 3 seconds the text ("CONTROLLER CONNECTED" / "CONTROLLER DISCONNECTED") for
// port/debug_window.cpp to draw over every screen (null: none). A text stand-in; Jeremy may draw a logo.
void Port_ControlsPadChanged(bool connected);
const char* Port_ControlsPadNoticeText();
void Port_ControlsPad(u16* buttons, s8* stickX, s8* stickY, s8* camX, s8* camY);   // Controller::ReadInput: B closes; open: no input
Gfx* Port_ControlsDraw(Gfx* g);              // N64Print::Draw
int Port_ControlsOpenPage();                 // scripts' `controls`: the page shown, -1 closed
// The data check: every page's text drawable in the game's font. Returns false with the first bad text.
bool Port_ControlsCheckTexts(char* why, int size);
