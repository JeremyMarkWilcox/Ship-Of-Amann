// PORT (stage N2, Q18): ONE-WAY WARNING. Code: src/port/no_return.cpp.
//
// Three trips in the game can't be undone, and nothing says so (found in the ROM's teleporters and flags,
// 2026-10-30):
//   - Shamsuk's Tower (the "EhudTower" region, entered from the Darkling Bog, Overworld cell (16, 17), door
//     "climbtop"): 170 teleporters inside, none leading out; the story's ending of the tower is the way out.
//   - Chaos Island: Captain Amann's ship from Port Saiid's dock (Overworld (3, 15)). The voyage is a scene: the dock's
//     dialogue object for scene 1062 (the storm, with Yeraza's branch) plays on the ship's deck (MiscInteriors (5, 1))
//     and lands the party on the island's beach (5, 22) through the next scene. The ship back is the beach scene 1065,
//     shown by computed flag 5031 (the island's business done); later trips use the "beacha" teleporter (flag 301).
//   - Cradawgh's (the Namer's) Isle: the same dock, scene 1057, landing at (1, 22); the ship back is scene 1071 at the
//     isle's beach, shown by computed flag 5088; later trips the "beach" teleporter.
// With the row set to WARN, stepping into such a teleporter or scene spot first asks, with the game's own choice box
// (the trap menu's), "... Go on?" (Go on / Stay). Only while the way back is closed (its flag clear). ORIGINAL (the
// default): no warning, as shipped.
#pragma once
#include "typedefs.h"
struct voxelObject;
struct playerData;

// teleporter_func and dialouge_vobject_func ask before going on: true = not now (the question is being asked, or was
// answered Stay a moment ago); false = go on (ORIGINAL, no entry for this object, the way back open, or Go on).
bool Port_NoReturnHold(voxelObject* v);
// U21: each map frame (ProcessVoxelObjects): a spot answered Stay holds until the player is seen off it.
void Port_NoReturnFrame(playerData* player);
