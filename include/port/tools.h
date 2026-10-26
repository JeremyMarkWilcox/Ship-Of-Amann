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

// T4 Warp (F2: map, cell, position; `warp <map> <cellX> <cellY> [<x> <z>]`): the player is teleported the way a
// loaded game places him (set_teleport_obj_loadgame: the map loaded, the player at (x, z) of the cell, snapped to
// the ground), with the screen's fade. Verification only: the walk's story flags are skipped. Only while walking.
void Port_ToolsRequestWarp(int map, int cellX, int cellY, float x, float z);
void Port_ToolsWarpTick();                 // (Controller.cpp)
// The current map's cells (its table, gLoadedMapIndecies: 21 x 29, from 1): does the cell exist? (The panel's grid;
// a warp on the current map to a missing cell is refused: the game crashes on one.)
bool Port_ToolsCellExists(int cellX, int cellY);

// T6 Flags and party (F2; `flag <n|name> on|off`, `recruit <name>`, `stat <member> <stat> <n>`): the event flags
// read and set (getEventFlag / setEventFlag; the named ones from Flagindecies.h, src/port/flag_names.inc); the party
// listed with each member's stats; a recruit added through Party::AddMember; a member's base stat set (no cap: the
// bug pass wants values the game's caps forbid, B01). Changes are done at once (the panel runs between retraces).
int Port_ToolsFlagCount();                 // the named flags
int Port_ToolsFlagNumber(int i);
const char* Port_ToolsFlagName(int i);
int Port_ToolsFlagFind(const char* name);  // -1 if unknown (a number parses as itself)
bool Port_ToolsFlagGet(int flag);
void Port_ToolsFlagSet(int flag, bool on);
int Port_ToolsRecruitCount();              // the recruitable characters
const char* Port_ToolsRecruitName(int i);
bool Port_ToolsRecruit(const char* name);  // added to the party (false: unknown, no room, or no game)
int Port_ToolsPartyCount();
const char* Port_ToolsPartyName(int member);
int Port_ToolsPartyStat(int member, int stat, bool base);   // stat: STAT_INT.. STAT_LV (0..6); base, or modded
bool Port_ToolsPartySetStat(int member, int stat, int value);
const char* Port_ToolsStatName(int stat);

// T7 Start an encounter (F2; `encounter <name> [<name>...]`, up to 12): a battle here and now with those enemies
// (the entities of itemIDList.h: GiantRat, Wolf, Goblin, Skeleton...), set up as a camp ambush is (the encounter
// record filled, the terrain of the spot, then the trek's combat state), so the game's own battle runs: flee allowed,
// no map object behind it, no guaranteed loot. Only while walking. Asked for; done at the next controller read.
int Port_ToolsEntityCount();               // the entities by name
const char* Port_ToolsEntityName(int i);
int Port_ToolsEntityFind(const char* name);   // the EntInd index, -1 if unknown
void Port_ToolsRequestEncounter(const int* entIndices, int count);
void Port_ToolsEncounterTick();            // (Controller.cpp)

// T5 Quick save / load and the save library: the game's save record (what the pak menu writes, QuestData::
// InitSaveFile) kept as a file `saves/library/<name>.sav` next to the exe, and loaded back the way the pause menu's
// Load Game does (QuestData::LoadFromMemPak, then the trek's reload state). F9 saves "quick", F10 loads it; the F2
// panel saves and loads by name; `save-as <name>`, `load <name>`. Only while walking on a map. Asked for from the
// keys, done at the next controller read.
void Port_ToolsSetSaveFolder(const char* folder);
void Port_ToolsRequestSave(const char* name);
void Port_ToolsRequestLoad(const char* name);
void Port_ToolsSaveTick();                 // (Controller.cpp)
int Port_ToolsSaveCount();                 // the library's files, for the panel (read once per call: cheap enough)
const char* Port_ToolsSaveName(int i);
