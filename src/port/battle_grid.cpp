// PORT (the battle tour, BT-05): a big fighter's start square. The ROM placed each fighter on its spawn point without
// a look at the others (Combat_GetSpawnPoint): the battlefields' points are 2-4 cells apart, so a 3- or 4-cell fighter
// (a Dracovern, a Manticore, a Sand Worm) stood inside another. Port_BattleFreeStart keeps the spawn point when its
// square is on the grid's ground, free, and (when either fighter is 2 cells or more) a cell clear of every fighter
// placed so far: the actor settles up to a cell from its start (its grid square is then rounded from where it
// stands), so squares that only touch can end up overlapping. Otherwise the nearest such square, ring by ring out to
// kSearch cells, the nearest by distance first.
// Used by: src/combat/Encounter.cpp (the party, Sholeh, the enemies). Declared in include/port/battle_grid.h.
#include "port/battle_grid.h"
#include "port/port_log.h"
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"

namespace {
bool Fits(CombatSubstructA* grid, int x, int z, int size) {
    if (x < 0 || z < 0 || x > 99 || z > 99 || !SquareIsFree(grid, (s8)x, (s8)z, (u8)size)) return false;
    if (!gCombatP) return true;
    for (int i = 0; i < 18; i++) {   // (the struct is cleared before the fighters are made: the rest are NULL)
        CombatEntity* o = gCombatP->combatEnts[i];
        if (!o || !o->charSheetP) continue;
        int ox = o->GetCoordXU8(), oz = o->GetCoordYU8(), os = o->size;
        int gap = (size >= 3 || os >= 3) ? 2 : (size >= 2 || os >= 2) ? 1 : 0;
        if (x < ox + os + gap && ox < x + size + gap && z < oz + os + gap && oz < z + size + gap) return false;
    }
    return true;
}
} // namespace

void Port_BattleFreeStart(CombatSubstructA* grid, u8* x, u8* z, u8 size, const char* name) {
    const int kSearch = 12;
    if (!grid || Fits(grid, *x, *z, size)) return;
    for (int r = 1; r <= kSearch; r++) {
        int bestX = -1, bestZ = -1, bestD = 1 << 30;
        for (int dz = -r; dz <= r; dz++)
            for (int dx = -r; dx <= r; dx++) {
                if (dx != -r && dx != r && dz != -r && dz != r) continue;   // this ring only
                int d = dx * dx + dz * dz;
                if (d >= bestD || !Fits(grid, *x + dx, *z + dz, size)) continue;
                bestX = *x + dx;
                bestZ = *z + dz;
                bestD = d;
            }
        if (bestX >= 0) {
            Port_Log("battle: %s (%u cells) starts at (%d, %d), not (%u, %u): the spawn point's square was taken", name ? name : "?",
                     size, bestX, bestZ, *x, *z);
            *x = (u8)bestX;
            *z = (u8)bestZ;
            return;
        }
    }
    Port_Log("battle: %s (%u cells) keeps its spawn point (%u, %u): no free square within %d cells", name ? name : "?", size, *x, *z,
             kSearch);
}
