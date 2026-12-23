// PORT: a save of its own before the last battle. The story ends in the courtyard of Gwernia Castle: Sheridan's scene there
// (dialogue 1276) leads into his battle, that into the last one, and that into the ending, with no moment between to
// save. So the save made on the way in is kept apart: the autosave writes it to a sixth file that its ring of five
// never writes over (port/autosave.h), and after the credits (or a defeat) Continue leads back there. The castle's gate
// stays open: a party can turn round, travel on and come back stronger.
//   - Every autosave in the courtyard, while Sheridan waits, is kept (coming in by a door makes one), but not one made
//     within his scene's spot: loaded, it would start the scene at once.
//   - One door leads right into that spot, the guard room's: there the save is made before the door opens.
//   - With ONE-WAY WARNING (port/no_return.h) the scene asks first, and says so when the save is there.
// Code: src/port/last_battle.cpp.
#pragma once

#include "typedefs.h"

struct voxelObject;

#define PORT_LAST_BATTLE_SCENE 1276   // Sheridan's (its spot in the courtyard: 10 units round (60, 46.6))

// Sheridan waits (the castle's gate reached, his battle not fought), and the player is in the courtyard with him.
bool Port_LastBattleHere();
// The same, and outside his scene's spot: an autosave made now is kept.
bool Port_LastBattleKeeps();
// At the top of teleporter_func: true at the guard room's door while its save is being made; the door then opens.
bool Port_LastBattleHold(voxelObject* v);
// Each frame of the map (ProcessVoxelObjects): the door again once the save is made.
void Port_LastBattleFrame();
// The question's text (port/no_return.cpp): with or without "the game has been saved".
const char* Port_LastBattleText();
