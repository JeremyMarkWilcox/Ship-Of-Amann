// PORT (U87, tracker Q84): OLD CONTROLLERS (Options, Controls; off by default). Off, SDL's DirectInput controller
// system is not started (SDL_HINT_JOYSTICK_DIRECTINPUT "0"). Measured with a stack catcher (2026-12-01, Jeremy's Xbox
// Series X pad): each time a controller connects or goes, SDL scans every input device on the PC on the game's main
// thread, DirectInput's scan (asking each device its product name) about 190 ms and again about 100 ms a moment after,
// HIDAPI's about 105 ms: the game stood still for up to 290 ms. Xbox, PlayStation and Switch pads don't need
// DirectInput (XInput, Windows.Gaming.Input, raw input and HIDAPI cover them); only old or generic USB pads and some
// N64-to-USB adapters do, so the line turns it back on for them. SDL reads it when the controllers start (the game's
// osContInit), so a change counts from the next start. CVar gAmannOldControllers; code: src/port/old_pads.cpp, the
// hint set in port/main.cpp.
#pragma once

void Port_OldPadsSet(bool on);   // the CVar, at start
bool Port_OldPadsOn();
// The options line: "OLD CONTROLLERS: ON" / "OFF"; Left/Right flip it; the saver writes the CVar (port/main.cpp)
const char* Port_OldPadsOptionText();
void Port_OldPadsOptionFlip();
void Port_OldPadsSetSaver(void (*saver)(bool on));
