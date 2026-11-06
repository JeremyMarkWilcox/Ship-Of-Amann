// PORT (stage O, O2): the autosave. A safety net against crashes: after each battle, through each door and at least
// every ten minutes of walking, the game is saved to the autosaves' own pak file (saves/autosave-pak.mpk) in a ring
// of five ("AUTOSAVE" files "1".."5", the oldest written over). Always on, no setting: the player's own saves
// (controller-pak-1.mpk) are never written by it, so an autosave can't cost anything. The "Autosaves" entry of the
// title's start menu and of the pause menu opens the Load page over the autosaves' pak, newest first.
// Code: src/port/autosave.cpp. Decisions: docs/PORT_PLAN.md (Stage O).
#pragma once

#include "typedefs.h"

#define PORT_AUTOSAVE_RING 5          // files kept
#define PORT_AUTOSAVE_FLOOR_MIN 10    // minutes of play between autosaves when nothing else triggers one
#define PORT_AUTOSAVE_SETTLE 45       // controller reads a trigger waits while walking (the map's fade-in has run)

// A trigger: a battle's results closed (GameCombat.cpp), a door taken (TeleportPlayer); the save is made a moment
// later, from the controller tick, once the player is walking on the map again.
void Port_AutosaveRequest(const char* why);
// Each controller read (src/engine/Controller.cpp, beside the test tools' ticks): the pending save, the floor.
void Port_AutosaveTick(u16 buttons);   // (port 1's buttons: Start hides the note before the pause copies the frame)
// The "Autosaving" indicator, bottom-right, for two seconds after a save (drawn over a walking frame, GameTrek.cpp).
Gfx* Port_AutosaveDraw(Gfx* g);
// The Autosaves page lists newest first: the pak index to read at `step` (0..15), from the ring's order.
u8 Port_AutosaveReadOrder(u8 step);
// Saves made this run (a script's `expect autosaves N`); the last one's log line is "autosave: ...".
int Port_AutosaveCount();
// U28 (the save tour; a script's `autosave due`): the ten minutes counted as gone. The next tick saves only where the
// game allows (walking, no fade, no conversation): it tests the gate, it doesn't bypass it.
void Port_AutosaveDue();
