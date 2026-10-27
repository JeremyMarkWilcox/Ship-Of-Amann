// PORT (stage K11k): fixes to the game's map objects (include/port/map_patch.h).
//
// B26, chests found already open. A chest is opened for good by its "opened" event flag (container openFlag) or its
// "blown up" flag (explodeFlag); three pairs of different chests share one, so opening the first shows the second
// opened, without its loot, before it was ever reached:
//   flag 1854  Overworld (2,14) map 3818 object 20 (50 gold, loot 0839, item 0113)   and  Overworld (5,9) map 3914
//              object 37 (100 gold)
//   flag 1654  Overworld (8,10) map 4028 object 56 (50 gold)   and  MiscInteriors (1,9) map 5272 object 14 (50 gold,
//              loot 0802); they share the blown-up flag 1655 too
//   flag 1928  GoblinCamp (3,9) map 13703 object 14 (loot 083D)   and  GoblinCamp (3,5) map 13710 object 12 (loot
//              083C), whose blown-up flag is 1928 as well
// The second chest of each pair gets flags of its own: 4990-4987, flags no dialogue, map object, computed flag or code
// uses (the data check lists the free ones and checks these). Left as they are: maps 4524 / 4526 (two versions of one
// Goblin Camp room, the same chest) and 4328 / 4332 (Overworld (15,16) and (15,17): the same chest twice, same loot).

#include "port/map_patch.h"

#include "borg/borg9.h"
#include "borg/borg9/b9voxel.h"

namespace {

enum Field : u8 { kOpenFlag, kExplodeFlag };

struct ObjectPatch {
    u32 file;
    u16 object;
    Field field;
    u16 rom;
    u16 now;
};

const ObjectPatch kPatches[] = {
    {3914, 37, kOpenFlag, 1854, 4990},      // B26
    {5272, 14, kOpenFlag, 1654, 4989},
    {5272, 14, kExplodeFlag, 1655, 4988},
    {13710, 12, kOpenFlag, 1928, 4987},
    {13710, 12, kExplodeFlag, 1928, 4987},
};

} // namespace

int Port_PatchMap(u32 index, Borg9Data* map) {
    if (!map || !map->voxelObjs) return 0;
    int changed = 0;
    for (const ObjectPatch& p : kPatches) {
        if (p.file != index || p.object >= map->voxelObjCount) continue;
        voxelObject& v = map->voxelObjs[p.object];
        if (v.header.type != VOXEL_Container) continue;
        u16& f = p.field == kOpenFlag ? v.container.openFlag : v.container.explodeFlag;
        if (f != p.rom) continue;   // not the ROM's value (or fixed already)
        f = p.now;
        changed++;
    }
    return changed;
}

int Port_MapPatchFlagCount() { return 4; }
u16 Port_MapPatchFlag(int i) { return (u16)(4990 - i); }
