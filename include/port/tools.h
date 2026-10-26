// PORT: test tools (stage T): debug-only switches the keys, the F2 panel and scripts set; never in the options menu.
// Code: src/port/tools.cpp. Each tool's own code lives where it acts (the main loop, the draw, the audio output, the
// game's input); this is the shared state.
#pragma once

#include "typedefs.h"

// T1 Turbo: game retraces per drawn frame (1 normal; F5 held: 4; `turbo <n>`). The main loop runs that many
// retraces, the draw skips all but the last (port/gfx_draw.cpp), the audio output drops its samples meanwhile
// (src/port/audio_out.cpp), so the game runs n times as fast, silently.
void Port_ToolsSetTurbo(int retracesPerFrame);
int Port_ToolsTurbo();

// T2 Skip: while on (F6 held; `skip on|off`), presses are fed to port 1 every few reads as the game's state asks:
// Start in a cinematic, A in a dialogue and in the after-battle screens, so the game's own paths run through
// them. Called with the pad each controller read (src/engine/Controller.cpp), after a script's pad.
void Port_ToolsSetSkip(bool on);
bool Port_ToolsSkip();
void Port_ToolsSkipPad(u16* buttons);

// T3 Win / lose the battle (F7 / Shift+F7 in combat; `win-battle`, `lose-battle`): every fighter of the other side
// dies through the game's own death (CombatEntity::Death: the counts, the crossbones, the loot and experience), the
// waiting reinforcements are given up, and a Z press ends the turn so the game's own ending runs (the victory text,
// the results, the loot). Asked for from the keys; done at the next controller read, in combat only.
void Port_ToolsRequestBattle(bool win);
void Port_ToolsBattleTick(u16* buttons);   // (Controller.cpp, after the skip tool)
