// =============================================================================
// Combat: the battlefield grid (CombatSubstructA, gCombatP->substruct)
//
// The battlefield is cut into a grid of cells (at most 100 x 100). Each cell
// keeps its ground height and whether a fighter stands on it. This code sets
// the grid up, marks where the fighters stand, and answers questions like
// "is this cell inside the field?", "is it free?", "is the step between two
// cells too high?" and "can one fighter see or reach another in a straight
// line?".
//
// Used by: the combat AI, moving fighters, choosing targets.
//
// ROM: 0x68490-0x69230 (Rev 1); yaml name "combat/substruct"
// =============================================================================
// BUILD: combat/substruct 68490   (yaml file name, ROM start: this file is finished and built into the ROM)
// All 17 functions match.

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "world/ZoneEngine.h"   // PORT (BT-01): MAPCENTER
#include "port/battle_grid.h"   // PORT (BT-01)

// Combat entity number i.
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// Set up the grid for battlefield number `battlefield`: its size, and the
// ground heights read from the map.
void init_combat_substruct(CombatSubstructA* grid, u8 battlefield) {
    grid->sizeX = get_borg9_floatB_X_ShortA(battlefield);
    grid->sizeY = get_borg9_floatB_Y_ShortB(battlefield);
    {   // PORT (the battle tour, BT-01): the grid reaches the ground's far edge (the ROM ignored the map's origin, so
        // spawn points past the grid's end held their fighters in place; port/battle_grid.h)
        const Borg9Data* map = &MAPCENTER.mapPointer->dat;
        grid->sizeX = Port_BattleGridCells(map->floatsA.x, map->floatsB.x, map->shortA);
        grid->sizeY = Port_BattleGridCells(map->floatsA.z, map->floatsB.y, map->shortB);
    }
    grid->centerY = grid->sizeY >> 1;
    grid->centerX = grid->sizeX >> 1;
    grid->area = grid->sizeX * grid->sizeY;
    grid->diagonal = (u8)_sqrtf(grid->sizeX * grid->sizeX + grid->sizeY * grid->sizeY);
    for (u32 i = 0; i < CStructALen; i++) {
        N64memset(grid->cells[i], 0, CStructALen);
        N64memset(grid->visited[i], 0, CStructALen);
    }
    Grid_FillHeights(battlefield, grid, grid->sizeX, grid->sizeY);
}

// Does nothing.
void NOOP_80070c94(CombatSubstructA* grid) {}

// The last column number.
u8 get_byte_A_min1(CombatSubstructA* grid) { return grid->sizeX - 1; }

// The last row number.
u8 get_combatSubstruct_byte_B_min1(CombatSubstructA* grid) { return grid->sizeY - 1; }

// The length of the grid's diagonal.
u8 get_byte_E(CombatSubstructA* grid) { return grid->diagonal; }

// How much higher cell (x2, y2) is than cell (x1, y1); 0x7F if either cell
// is outside the field.
s8 HeightDifference(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2) {
    if (SquareOutsideField(grid, x1, y1, 1) || SquareOutsideField(grid, x2, y2, 1)) return 0x7F;
    return (grid->cells[x2][y2] & 0x7F) - (grid->cells[x1][y1] & 0x7F);
}

// Is the step from (x1, y1) up to (x2, y2) low enough to see over?
bool CanSeeOverStep(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2) {
    return HeightDifference(grid, x1, y1, x2, y2) < 2;
}

// Does a fighter stand anywhere in the size x size square at (x, y)?
u8 combat_substruct_lookup(CombatSubstructA* grid, u8 x, u8 y, u8 size) {
    for (u8 i = y; i < y + size; i++) {
        for (u8 j = x; j < x + size; j++) {
            if (!SquareOutsideField(grid, j, i, 1) && (grid->cells[j][i] & 0x80)) return true;
        }
    }
    return false;
}

// Does the size x size square at (x, y) reach outside the field?
bool SquareOutsideField(CombatSubstructA* grid, s8 x, s8 y, u8 size) {
    for (s8 i = y; i < y + size; i++) {
        for (s8 j = x; j < x + size; j++) {
            if (j < 0 || i < 0 || j >= grid->sizeX || i >= grid->sizeY) return true;
        }
    }
    return false;
}

// Is the size x size square at (x, y) inside the field and free?
bool SquareIsFree(CombatSubstructA* grid, s8 x, s8 y, u8 size) {
    bool free = false;
    if (!SquareOutsideField(grid, x, y, size)) free = !combat_substruct_lookup(grid, x, y, size);
    return free;
}

// Is the step from (x1, y1) up to (x2, y2) low enough to walk?
bool CanWalkStep(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2) {
    return HeightDifference(grid, x1, y1, x2, y2) < 3;
}

// Can a fighter at (x1, y1) see (x2, y2)? Walks the straight line between
// them, cell by cell: false if it leaves the field, passes another fighter
// or climbs too high on the way.
bool CanSeeCell(CombatSubstructA* grid, u8 x1, u8 y1, u8 x2, u8 y2) {
    // (declared once for both directions, as in the original: the two loops share their registers)
    s8 x;
    s8 y;
    float slope, start;
    s8 dx = x1 - x2;
    s8 dy = y1 - y2;
    if (dx == 0 && dy == 0) return true;
    u8 lastX = x1;
    u8 lastY = y1;
    s32 absX = dx < 0 ? -dx : dx;
    s32 absY = dy < 0 ? -dy : dy;
    if (absY < absX) {
        // mostly along x: y = slope * x + start
        slope = (float)dy / (float)dx;
        start = (float)y1 - slope * (float)x1;
        s8 step = dx < 0 ? 1 : -1;
        for (x = x1 + step; x < x2; x += step) {
            y = (u8)(slope * x + start);
            // off the field, a fighter in the way, or a step up we can't see over
            // (written this way to match the original: one test, so the early return stays inside the loop)
            if (SquareOutsideField(grid, x, y, 1) ||
                (combat_substruct_lookup(grid, x, y, 1) && CanSeeOverStep(grid, x, y, x2, y2)) ||
                (!CanSeeOverStep(grid, lastX, lastY, x, y) && CanSeeOverStep(grid, lastX, lastY, x2, y2)))
                return false;
            lastX = x;
            lastY = y;
        }
    }
    else {
        // mostly along y: x = slope * y + start
        slope = (float)dx / (float)dy;
        start = (float)x1 - slope * (float)y1;
        s8 step = dy < 0 ? 1 : -1;
        for (y = y1 + step; y < y2; y += step) {
            x = (u8)(slope * y + start);
            // off the field, a fighter in the way, or a step up we can't see over
            // (written this way to match the original: one test, so the early return stays inside the loop)
            if (SquareOutsideField(grid, x, y, 1) ||
                (combat_substruct_lookup(grid, x, y, 1) && CanSeeOverStep(grid, x, y, x2, y2)) ||
                (!CanSeeOverStep(grid, lastX, lastY, x, y) && CanSeeOverStep(grid, lastX, lastY, x2, y2)))
                return false;
            lastX = x;
            lastY = y;
        }
    }
    return true;
}

// Mark the size x size square at (x, y) as taken by a fighter.
void MarkSquareTaken(CombatSubstructA* grid, s8 x, s8 y, u8 size) {
    if (!SquareOutsideField(grid, x, y, size)) {
        for (u8 i = y; i < y + size; i++) {
            for (u8 j = x; j < x + size; j++) grid->cells[j][i] |= 0x80;
        }
    }
}

// Mark the size x size square at (x, y) as free.
void MarkSquareFree(CombatSubstructA* grid, s8 x, s8 y, u8 size) {
    if (!SquareOutsideField(grid, x, y, size)) {
        for (u8 i = y; i < y + size; i++) {
            for (u8 j = x; j < x + size; j++) grid->cells[j][i] &= ~0x80;
        }
    }
}

// Read the ground heights of this battle's field again (all cells free).
void ResetGroundHeights(CombatSubstructA* grid) {
    Grid_FillHeights(gCombatP->encounter_dat->battlefield, grid, grid->sizeX, grid->sizeY);
}

// Rebuild the grid: fresh ground heights, then mark the cells of every
// fighter still in the battle.
void RebuildGrid(CombatSubstructA* grid) {
    ResetGroundHeights(grid);
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = CombatEnt(i);
        if (!Entity::isDead(ent->charSheetP) && !ent->Flag6())
            MarkSquareTaken(grid, ent->GetCoordXU8(), ent->GetCoordYU8(), ent->size);
    }
}

// Is the straight line from `from` to `to` clear? False if it hits the map,
// or passes through a fighter (other than entities `skipA` and `skipB`).
u8 LineIsClear(CombatSubstructA* grid, vec3f* from, vec3f* to, u8 skipA, u8 skipB) {
    vec3f line;    // from -> to
    STACK_PAD(line);
    vec3f dir;     // the same, length 1 (or scaled)
    STACK_PAD(dir);
    vec3f nearest; // first: from -> fighter, then: the closest point on the line
    STACK_PAD(nearest);
    vec3f fighter; // where the fighter stands (or where the map was hit)
    STACK_PAD(fighter);
    Vec3Sub(&line, to, from);
    Vec3Copy(&line, &dir);
    float length = Vec3Normalize(&dir);
    if (length <= NORMALIZE_MIN) return true;
    if (CheckCollision(&MAPCENTER.mapPointer->dat, from, to, 0.1f, &fighter, NULL, 0)) return false;
    CombatBlock* combat = COMBAT_BLOCK;
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        if (i == skipA || i == skipB) continue;
        CombatEntity* ent = CombatEnt(i);
        if (ent == NULL || Entity::isDead(ent->charSheetP) || ent->Flag6()) continue;
        playerData* actor = combat->combatActors[i];
        Vec3Copy(&actor->collision.pos, &fighter);
        Vec3Sub(&nearest, &fighter, from);
        float along = Vec3Dot(&line, &nearest);
        if (along != 0.0f) {
            along /= length;
            Vec3Scale(&dir, along);
            Vec3Sum(&nearest, &dir, from);
            if (Vec3Dist(&nearest, &fighter) <= actor->collision.radius) return false;
            Vec3Scale(&dir, 1.0f / along);
        }
    }
    return true;
}
