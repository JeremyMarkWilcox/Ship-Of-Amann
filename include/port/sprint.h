// PORT: sprinting (stage I0). Alaron has no speed number: each frame the engine ticks his animation once per
// elapsed frame and moves him by the animation's own step (Actor.cpp, "walk with the animation's own step"). So a
// sprint lengthens that step: while it is on, each step of the player's walk or run (not sneaking, not in combat)
// carries him up to twice as far (U96: a run 2.5 times with RUN SPEED FASTER, below), the animation at its own rate (Jeremy: a longer stride looks better than faster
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
float Port_SprintFactor();                  // the step's factor last given: 1 .. 2 (2.5 a FASTER run)
// Once per frame for Alaron on the map, for `delta` elapsed frames (gait: 0 neither, 1 a walk, 2 a run): ramps the
// sprint and returns the factor the animation's step is multiplied by: a walk 1 to 2 with the sprint; a run 1 to 2,
// or with RUN SPEED FASTER 1.5 to 2.5. 1 for anything else.
float Port_SprintStep(s16 delta, int gait);
// (U96) The camera's follow on the map catches up this many times faster (the factor while he walks or runs faster
// than the game's own pace, else 1), so the gap it trails him by stays as at the game's own run (Camera.cpp).
float Port_SprintCameraPace();
// (U96, Jeremy 2026-12-02: "Alaron's run speed could be x1.5 speed of his normal speed, all of the time. And bump it
// up to 2.5 when sprint is on"): RUN SPEED (Options, Controls): ORIGINAL or FASTER (the default for players; a script
// starts at ORIGINAL, U46g; script word `run-speed original|faster`). CVar gAmannRunSpeed (1 FASTER).
void Port_RunSpeedSet(bool faster);
bool Port_RunSpeedFaster();
const char* Port_RunSpeedOptionText();
void Port_RunSpeedOptionFlip();
void Port_RunSpeedSetSaver(void (*saver)(bool faster));
// The options menu's line (stage I3): "SPRINT: ON" / "SPRINT: OFF" (the feature allowed or not); Left/Right flip it;
// the saver writes the CVar (port/main.cpp).
const char* Port_SprintOptionText();
void Port_SprintOptionFlip();
void Port_SprintSetSaver(void (*saver)(bool allowed));
// (U84, Jeremy 2026-12-01: "a small pop up for when sprint is turned on or off with the L stick pressed in. Last 2 - 3
// secs"): the key's toggle shows "SPRINT ON" / "SPRINT OFF" for 2.5 seconds at the top right, under the autosave's note
// (the bottom right has the compass or the corner map), on the map only. Drawn by GameTrek.cpp after the autosave's.
Gfx* Port_SprintDraw(Gfx* g);
