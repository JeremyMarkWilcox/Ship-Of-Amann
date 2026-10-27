// PORT (stage K11h): fixes to the game's computed event flags (the rules of flags 5001 and up), applied when the flag
// table loads. Code: src/port/flag_patch.cpp.
//
// Each fix names the flag and the rule and inputs it has in the ROM; a rule that doesn't read so is left alone. The
// computed flags are worked out again from the plain ones after every load, so a fix also holds for old saves.

#pragma once

struct GameStateFunnel;

// Apply the fixes to the converted table (before its flags are first computed). Returns how many rules it changed.
int Port_PatchFlagRules(GameStateFunnel* states);
