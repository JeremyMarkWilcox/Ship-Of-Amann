// PORT: sprinting (stage I0). Alaron has no speed number: each frame the engine ticks his animation once per
// elapsed frame and moves him by the animation's own step (Actor.cpp, "walk with the animation's own step"). So a
// sprint lengthens that step: while it is on, each step of the player's walk or run (not sneaking, not in combat)
// carries him up to twice as far, the animation at its own rate (Jeremy: a longer stride looks better than faster
// legs; the other way, extra animation ticks, was tried and dropped). The factor ramps up and down over about half a second, so the change looks like him picking up the
// pace rather than a switch. A toggle: the key (Shift) turns it on, the key again turns it off; off at start (vanilla). Scripts:
// `sprint on|off`. CVar gAmannSprint 0 disables the feature (the key does nothing). Code: src/port/sprint.cpp.
#pragma once

#include "typedefs.h"

void Port_SprintSetAllowed(bool allowed);   // the CVar (default allowed)
bool Port_SprintAllowed();
void Port_SprintToggle();                   // the key
void Port_SprintSet(bool on);               // a script, or the panel
bool Port_SprintOn();                       // the toggle's state
float Port_SprintFactor();                  // the current pace, 1 (ramped) .. 2
// Once per frame for the player's walk or run, for `delta` elapsed frames: ramps the pace and returns the factor the
// animation's step is multiplied by (1 when off and ramped down).
float Port_SprintStep(s16 delta);
// The options menu's line (stage I3): "SPRINT: ON" / "SPRINT: OFF" (the feature allowed or not); Left/Right flip it;
// the saver writes the CVar (port/main.cpp).
const char* Port_SprintOptionText();
void Port_SprintOptionFlip();
void Port_SprintSetSaver(void (*saver)(bool allowed));
// (U84, Jeremy 2026-12-01: "a small pop up for when sprint is turned on or off with the L stick pressed in. Last 2 - 3
// secs"): the key's toggle shows "SPRINT ON" / "SPRINT OFF" for 2.5 seconds at the top right, under the autosave's note
// (the bottom right has the compass or the corner map), on the map only. Drawn by GameTrek.cpp after the autosave's.
Gfx* Port_SprintDraw(Gfx* g);
