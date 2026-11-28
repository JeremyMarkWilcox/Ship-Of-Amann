// PORT (U77, Jeremy 2026-11-28, F11 report 2026-11-28-123457: "We should add a popup when the portal is 'found'"; then
// "the pop up would just be letting you know you found it until you can access it then a popup to travel should come
// up"; no setting). Code: src/port/portal.cpp.
//
// How the game's stone portals work (found in the ROM's map objects 2026-11-28, check_borg's AMANN_CELL_OBJECTS):
// each gate (the swirl model, Borg 5 #3156) has a trigger that sets its own flag when the party walks in, and a door
// (a teleporter you use with A) to its twin that works only once the twin's flag is set: Zurene's "if the portals match
// and one has laid a feeling hand upon them both" (dialogue 922). The pairs: Gwernia Castle (4, 17,3) flag 2135 and
// Erromon (7, 3,12) flag 2136; the keep's two arches (MiscInteriors 6, 1,5) flag 2132 with the Jundar one (11, 13,1)
// flag 3644 and Shamsuk's Tower's inner one (12, 7,17: 5542 = 2132 and not 458); the Chaos Island cave (15, 3,1) flag
// 3267 for the island's (0, 6,23); the forest clearing (0, 9,8) flag 2134, whose way to the tower's foot (0, 16,17) is
// opened by the story (458). Nothing in the game said a gate was touched, or that its twin was open.
//
// Now: walking into a gate the first time shows a note ("Portal found..."); standing in a gate whose door works asks
// "Travel through the portal?" (Travel / Stay; A at the door still travels at once, as shipped). After Stay, or arriving
// through the twin, it asks again only once the player has stepped out of the gate.
#pragma once
#include "typedefs.h"
struct playerData;

// trigger_vobject_func (ObjectJumpTables.cpp): a set-flag trigger set `flag`, clear before (`wasSet` false).
void Port_PortalTriggered(u16 flag, bool wasSet);
// Each map frame (ProcessVoxelObjects): the travel question.
void Port_PortalFrame(playerData* player);
