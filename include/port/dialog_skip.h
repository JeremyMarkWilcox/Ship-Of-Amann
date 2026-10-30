// PORT (L9): holding Start for 3 seconds in a conversation or scene skips it to its next question.
// Always available (no setting: nothing happens without a deliberate 3-second hold; Start does nothing in a
// conversation as shipped). Code: src/port/dialog_skip.cpp.
//
// While Start is held a bar fills (after half a second, so a tap shows nothing; letting go cancels). Full, the
// conversation runs on silently at turbo speed with A pressed for the player, so every line runs through the game's own
// path (flags, items, members joining, a shop, a trainer or a battle starting). It stops at a question (two or more
// answers: the player chooses at normal speed) or when the conversation is over. To skip on after a question, answer
// it and hold Start again (Start must be let go first).
#pragma once

#include "typedefs.h"

#define PORT_DIALOG_SKIP_HOLD 180   // controller reads (3 seconds; 5 at first: "longer than I thought", Jeremy)

// Each controller read, with port 1's buttons (src/engine/Controller.cpp, after a script's and the test tools' pads).
void Port_DialogSkipPad(u16* buttons);
// Game retraces per drawn frame while skipping (8), else 1 (the main loop: like the test tools' turbo; the audio is
// dropped meanwhile).
int Port_DialogSkipRetraces();
bool Port_DialogSkipping();
// The hold bar, drawn over a conversation frame (Dialog_GameState).
Gfx* Port_DialogSkipDraw(Gfx* g);
