// The combat grid: cells, walls and path finding.
// Code: src/combat/grid/CombatGrid.cpp, src/combat/grid/GridPath.cpp, src/combat/grid/GridMap.cpp

#pragma once

#include "engine/mathN64.h"

#define CStructALen 100

// The battlefield as a grid of cells (gCombatP->substruct). Used to find
// out where fighters can stand and walk, and who can see whom.
struct CombatSubstructA {
    u8 cells[CStructALen][CStructALen];   // [x][y]: ground height (& 0x7F), 0x80 = someone stands here
    u8 visited[CStructALen][CStructALen]; // [x][y]: path search marks
    u16 area;       // sizeX * sizeY
    u8 sizeX;       // grid width in cells
    u8 sizeY;       // grid depth in cells
    u8 centerX;     // sizeX / 2
    u8 centerY;     // sizeY / 2
    u8 diagonal;    // length of the grid's diagonal: the longest path
    u8 pad;
};

//combine into class methods?
//Definitely rename once better understood.

void init_combat_substruct(CombatSubstructA* grid, u8 battlefield);
void NOOP_80070c94(CombatSubstructA* grid);
u8 get_byte_A_min1(CombatSubstructA* grid);
u8 get_combatSubstruct_byte_B_min1(CombatSubstructA* grid);
u8 get_byte_E(CombatSubstructA* grid);
s8 HeightDifference(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2);
bool CanSeeOverStep(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2);
u8 combat_substruct_lookup(CombatSubstructA* grid, u8 x, u8 y, u8 size);
bool SquareOutsideField(CombatSubstructA* grid, s8 x, s8 y, u8 size);
bool SquareIsFree(CombatSubstructA* grid, s8 x, s8 y, u8 size);
bool CanWalkStep(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2);
bool CanSeeCell(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2);
void MarkSquareTaken(CombatSubstructA* grid, s8 x, s8 y, u8 size);
void MarkSquareFree(CombatSubstructA* grid, s8 x, s8 y, u8 size);
void ResetGroundHeights(CombatSubstructA* grid);
void RebuildGrid(CombatSubstructA* grid);
u8 LineIsClear(CombatSubstructA* grid, vec3f* from, vec3f* to, u8 skipA, u8 skipB);
void StepInDirection(CombatSubstructA *grid, u8 dir, s8* x, s8* y);
s16 CutPathLoops(CombatSubstructA*,s8,s8,s16,s8 (*)[2]);
s16 ShortenPath(CombatSubstructA*,s8,s8,s16,s8 (*)[2]);
bool RateNeighbours(CombatSubstructA* grid, s8 x, s8 y, s8 goalX, s8 goalY, u16* choices, u8 size);
u32 BestDirection(CombatSubstructA* grid, u16* choices);
s16 FindPath(CombatSubstructA*,s8,s8,u8,u8,u8,s8 (*)[2]);
u32 DirectionTo(CombatSubstructA *grid,u8 x0,u8 y0,u8 x1,u8 y1);
void StepTowardsCell(CombatSubstructA *grid, u8* x, u8* y, u8 toX, u8 toY);

u32 get_borg9_floatB_X_ShortA(u8 battlefield);
u32 get_borg9_floatB_Y_ShortB(u8 battlefield);
void Grid_FillHeights(u8 battlefield, CombatSubstructA *grid, u8 sizeX, u8 sizeY);

// Mark the cells of fighter `CEnt` as free on the combat grid.
#define FREE_FIGHTER_CELLS(CEnt) MarkSquareFree(&gCombatP->substruct,CEnt->GetCoordXU8(),CEnt->GetCoordYU8(),CEnt->size)