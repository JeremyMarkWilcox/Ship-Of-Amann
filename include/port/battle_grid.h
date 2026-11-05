// PORT (the battle tour, BT-01): the battle grid's size. The ROM sizes the grid (init_combat_substruct) as the map's
// sections x section size, counted from cell 0, but a battlefield's ground starts at the map's origin (floatsA), and
// the spawn points stand on that ground: on eleven of the 28 battlefields points lie past the grid's end, where a
// fighter can't walk (HeightDifference says outside), and on battlefield 20 (terrain 18) the grid misses the ground
// entirely. The port's grid runs from cell 0 to the ground's far edge (origin + sections x size), as the ROM rounds it,
// at most the grid array's 100 cells. A negative origin keeps the ROM's size.
// Used by: src/combat/grid/CombatGrid.cpp (init_combat_substruct), port/check_borg.cpp (CheckBattleGrids).
#pragma once

#include "typedefs.h"

struct CombatSubstructA;
// BT-05 (src/port/battle_grid.cpp): a new fighter's start moved to the nearest free square of its size when its spawn
// point's square is taken, off the ground, or (for big fighters) touching another (the ROM let big fighters stand
// inside each other). <name> for the log.
void Port_BattleFreeStart(CombatSubstructA* grid, u8* x, u8* z, u8 size, const char* name);

inline u8 Port_BattleGridCells(float origin, float sectionSize, u16 sections) {
    float size = sectionSize * (s16)sections;
    if (origin > 0.0f) size += origin;
    u32 cells = size > 0.0f ? (u8)(int)(size + 0.5) : (u8)-(int)(0.5 - size);
    return cells > 100 ? 100 : (u8)cells;
}
