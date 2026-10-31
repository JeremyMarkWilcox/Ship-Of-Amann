// PORT (stage N8, Q17): MOVEMENT EDGE. Code: src/port/move_edge.cpp.
//
// In a battle a fighter may move anywhere within a circle of radius moveRange (CombatEntity::SetMovementRange: from
// dexterity, 3 to 13 units; 1 next to an enemy, while playing music or near the Shadow) around where the turn
// began: the stick walks the actor freely and edit_playerdat_combat_pos (Actor.cpp) holds it inside that circle.
// The game shows the circle as a ring of pennants (CombatMarkers::Create) at moveRange + the body's radius, only
// 6 of them for a range up to 3, 16 up to 7, 20 beyond: a hexagon of dots 3.4 units apart for a new fighter, and
// nothing between the dots. With the row (PORT_ENH_MOVE_EDGE):
//  - DENSE: the same pennants, one every kPortMarkerSpacing units of the ring all the way round (at most
//    PORT_MARKER_MAX);
//  - RING: the game's pennants and a thin translucent line laid on the ground at the true edge (radius moveRange,
//    not + the body's radius), sampled every half unit and placed on the map as the pennants are.
// Both for every fighter's turn (the party's and the computer's). ORIGINAL: as shipped.
#pragma once

#include "typedefs.h"

struct CombatEntity;
struct Borg9Data;
union Gfx;

constexpr float kPortMarkerSpacing = 0.75f;   // DENSE: units of the ring per pennant (a pennant is 0.41 wide)

// How many pennants the ring gets: the game's count (CombatMarkers::SetCount) as shipped; DENSE and RING fill the ring.
int Port_MoveEdgeCount(float ringRadius, int gameCount);
// RING: lay the line around `ent` at its moveRange (called at the end of CombatMarkers::Create). Else: no line.
void Port_MoveEdgeBandCreate(CombatEntity* ent, Borg9Data* mapDat);
// Draw the line (nothing when there is none).
Gfx* Port_MoveEdgeBandRender(Gfx* g);
// Forget the line (CombatMarkers::Free).
void Port_MoveEdgeBandClear();
