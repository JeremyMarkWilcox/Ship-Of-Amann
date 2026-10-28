// PORT (stage K11h): fixes to the game's computed event flags (the rules of flags 5001 and up), applied when the flag
// table loads. Code: src/port/flag_patch.cpp.
//
// Each fix names the flag and the rule and inputs it has in the ROM; a rule that doesn't read so is left alone. The
// computed flags are worked out again from the plain ones after every load, so a fix also holds for old saves.

#pragma once

struct GameStateFunnel;

// Apply the fixes to the converted table (before its flags are first computed). Returns how many rules it changed.
int Port_PatchFlagRules(GameStateFunnel* states);

// K11m: flags that follow from others (B11: the Jundar Gate passed means its riddle no longer needs Pandara's help, so
// her pre-gate scene is done). setEventFlag calls this after setting `flag`; it sets what that implies.
void Port_FlagSetImplies(unsigned short flag);
// After a save's flags load: what they imply is set too (a save made before the fix).
void Port_ApplyFlagImplications(GameStateFunnel* states);

