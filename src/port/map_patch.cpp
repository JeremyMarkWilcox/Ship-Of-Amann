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
//   flag 1985  GoblinCamp (5,7) map 13652 object 33 (loot 083D)   and  GoblinCamp (5,3) map 13653 object 15 (loot
//              083C): their blown-up flag (U13, sweep 3 C-02: one exploding removed the other untouched)
// The second chest of each pair gets flags of its own: 4990-4987 and 4981, flags no dialogue, map object, computed flag or code
// uses (the data check lists the free ones and checks these). Left as they are: maps 4524 / 4526 (two versions of one
// Goblin Camp room, the same chest) and 4328 / 4332 (Overworld (15,16) and (15,17): the same chest twice, same loot).
//
// B14, a floating palm (K11o). Where the bog meets the beach to its east: Overworld (17,18), map 4418 object 11, a
// scene object of model 2888 (a tree used 263 times, the only one off the ground) stands at y -24.9058, 2.59 above the
// ground triangle under it (the data check's floating-model listing, AMANN_FLOATERS). It is set on the ground: -27.49.
//
// E05, treasures that refill (stage L). A treasure is gone for good by its own event flag: a chest, bag, box or barrel
// by its "opened" flag, a loose pile or item (type misc) by its header's flag B (set when taken; VOXEL_Used says which
// way) and flag C (read when the map loads). Without one only the voxel chart remembers it was taken, for ten door
// trips (the chart is how the game's reagent plants regrow and its unflagged monster packs come back: kept). Four
// treasures have none, unlike every other in the game, and refill:
//   map 4300 object 37  Overworld (14,21)        a barrel: 1000 gold, loot 083A, item 1008      opened flag 4986
//   map 4735 object 45  MiscInteriors (11,3)     a chest: 1500 gold, loot 0827, item 1009       opened flag 4985
//   map 4723 object 37  MiscInteriors (9,9)      a pile of 555 gold                             flags B, C 4984
//   map 4741 object 25  Erromon (3,1)            a pile of 444 gold (the tracker's back room)   flags B, C 4982
// The two piles' bits also lose VOXEL_Used (4780 -> 4580, as every other pile): with it, taking one sets the flag off.
//
// U15 (sweep 4, C4-01 and C4-02; Jeremy 2026-11-03: "fix"), monster parties whose size doesn't fit their list.
// make_enemy_encounter adds each entry's minimum, then a random extra up to its maximum, stopping at the party's
// maximum size; below its minimum size the battle is one lone Skeleton (Emergency_skeleton_func):
//   map 4345 object 27  Overworld (15,25)  4 Skeleton Archers and 1-2 Wights (levels 12-22), size 6-6: half the time
//                       5, so a lone Skeleton, and winning sets its flag (3725): the party gone for good. Size 5-6.
//   map 4034 object 4   Overworld (8,12)   2 Dire Wolves, 3 Human Bandits, 3 Bandit Woodsmen and their Bandit Boss
//                       (level 15), size 8-8: the Boss never came. Size 9-9.
//   map 3911 objects 3, 5  Overworld (5,8)  a Bandit Woodsman and 2 Human Bandits, size 2-2: one Bandit never came.
//                       Size 3-3.
// Left as shipped: (6,14) object 3 and (10,16) object 5 list the same enemy twice (2 Wolves twice, 1 Darkenbat twice:
// a cap, it seems), and (15,23) object 3's 13 (a Chaos Slayer, 12 Chaos Warriors) pass a battle's 12 places.
//
// U18 (the door tour; Jeremy 2026-11-04: "do all 5"), door arrivals that hide Alaron from the camera. A door's
// arrival point (a reference point of the map it leads to) gives where the player stands and, through its direction,
// which way he faces (TeleportPlayer: facing = -direction); the camera then follows from behind, outdoors always
// (camera mode 0), indoors from where the door's camera point or the fallback puts it. Four arrivals put it inside
// something:
//   map 4074 object 122  Overworld (9,12) "i12farmexit"     out of the farmhouse, turned away from its door: the
//   map 4074 object 124  Overworld (9,12) "i12farmexit2"    camera sits in the house. Every other building exit
//   map 6120 object 26   Ugarit (13,1) "weap_train_exit"    faces its door with the camera out in the open; these
//                        three are turned round to match (the Ugarit one: the camera stood in a pillar).
//   map 6288 object 69   JundarInteriors (1,1) "ApprenQtrL1"  the room's own camera (at Tal_mage_1) sees the spot
//                        through a pillar; moved 1 along the wall (z 9.20 -> 10.20), clear of it.
// Not changed: Ugarit (7,1) "hallwayB", the door into the floating room (its cyan void and floating blocks are the
// room's design; Alaron is in view).

// U26 (the dialogue tour, DL-02; Jeremy 2026-11-05: "drop the object"), the placeholder scene in Erromon (1,9): map 4731
// object 2, a dialogue object of size 1 at (3.4, 0.6, 16.1) that starts dialogue 994 ("Hey, dude, this dialog isn't
// BORGED yet", one line) as a scene on map 0 cell (0,0): no camera can be made there and the game stops with its own
// "numFoci < 2". Its size is set to 0: nothing can touch it. (Every other dialogue object was walked into by the tour.)

#include "port/map_patch.h"
#include "port/cart_travel.h"   // U33 (Q36)

#include "borg/borg9.h"
#include "borg/borg9/b9voxel.h"

namespace {

enum Field : u8 { kOpenFlag, kExplodeFlag, kPosY, kFlagB, kFlagC, kBits, kMinSize, kMaxSize };

struct ObjectPatch {
    u32 file;
    u16 object;
    Field field;
    u16 rom;          // a flag or bits field: the ROM's value and the new one
    u16 now;
    float romY = 0;   // kPosY: the ROM's height (to 0.001) and the new one
    float nowY = 0;
};

const ObjectPatch kPatches[] = {
    {3914, 37, kOpenFlag, 1854, 4990},      // B26
    {5272, 14, kOpenFlag, 1654, 4989},
    {5272, 14, kExplodeFlag, 1655, 4988},
    {13710, 12, kOpenFlag, 1928, 4987},
    {13710, 12, kExplodeFlag, 1928, 4987},
    {13653, 15, kExplodeFlag, 1985, 4981},  // U13 (C-02)
    {4418, 11, kPosY, 0, 0, -24.9058f, -27.49f},   // B14
    {4300, 37, kOpenFlag, 0, 4986},         // E05
    {4735, 45, kOpenFlag, 0, 4985},
    {4723, 37, kFlagB, 0, 4984},
    {4723, 37, kFlagC, 0, 4984},
    {4723, 37, kBits, 0x4780, 0x4580},
    {4741, 25, kFlagB, 0, 4982},
    {4741, 25, kFlagC, 0, 4982},
    {4741, 25, kBits, 0x4780, 0x4580},
    {4345, 27, kMinSize, 6, 5},             // U15 (C4-01)
    {4034, 4, kMinSize, 8, 9},              // U15 (C4-02)
    {4034, 4, kMaxSize, 8, 9},
    {3911, 3, kMinSize, 2, 3},
    {3911, 3, kMaxSize, 2, 3},
    {3911, 5, kMinSize, 2, 3},
    {3911, 5, kMaxSize, 2, 3},
};

// U18: a reference point's direction (place false) or place on the ground (place true), x and z: the ROM's (to 0.001)
// and the new
struct PointPatch {
    u32 file;
    u16 object;
    u16 id;
    bool place;
    float romX, romZ, nowX, nowZ;
};

const PointPatch kPointPatches[] = {
    {4074, 122, 32768, false, -1.0f, 0.0f, 1.0f, 0.0f},                  // i12farmexit: turned to the farmhouse
    {4074, 124, 32770, false, 0.0f, -1.0f, 0.0f, 1.0f},                  // i12farmexit2
    {6120, 26, 32770, false, 0.37378f, -0.927518f, -0.37378f, 0.927518f},   // weap_train_exit
    {6288, 69, 32778, true, 25.113335f, 9.196542f, 25.113335f, 10.196542f}, // ApprenQtrL1: out from behind the pillar
};

bool Near(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }

} // namespace

int Port_PatchMap(u32 index, Borg9Data* map) {
    if (!map || !map->voxelObjs) return 0;
    int changed = 0;
    for (const PointPatch& p : kPointPatches) {   // U18
        if (p.file != index || p.object >= map->voxelObjCount) continue;
        voxelObject& v = map->voxelObjs[p.object];
        if (v.header.type != VOXEL_ReferencePoint || v.refpoint.refpointID != p.id) continue;
        float& x = p.place ? v.header.pos.x : v.refpoint.position.x;
        float& z = p.place ? v.header.pos.z : v.refpoint.position.z;
        if (!Near(x, p.romX) || !Near(z, p.romZ)) continue;   // not the ROM's (or fixed already)
        x = p.nowX;
        z = p.nowZ;
        changed++;
    }
    if (index == 4731 && map->voxelObjCount > 2) {   // U26 (the dialogue tour DL-02): the placeholder scene's object
        voxelObject& v = map->voxelObjs[2];
        if (v.header.type == VOXEL_Dialouge && v.dialoug.borg_13 == 994 && Near(v.header.size, 1.0f)) {
            v.header.size = 0.0f;   // nothing can touch it
            changed++;
        }
    }
    for (const ObjectPatch& p : kPatches) {
        if (p.file != index || p.object >= map->voxelObjCount) continue;
        voxelObject& v = map->voxelObjs[p.object];
        if (p.field == kPosY) {
            if (v.header.type != VOXEL_Scene) continue;
            float d = v.header.pos.y - p.romY;
            if (d > 0.001f || d < -0.001f) continue;   // not the ROM's height (or fixed already)
            v.header.pos.y = p.nowY;
            changed++;
            continue;
        }
        if (p.field == kMinSize || p.field == kMaxSize) {
            if (v.header.type != VOXEL_MonsterParty) continue;
            u16& n = p.field == kMinSize ? v.monster.minsize : v.monster.maxsize;
            if (n != p.rom) continue;   // not the ROM's size (or fixed already)
            n = p.now;
            changed++;
            continue;
        }
        if (v.header.type != VOXEL_Container) continue;
        if (p.field == kBits) {   // (the activity bit, VOXEL_Active, is the game's to set: compared without it)
            if ((u16)(v.header.Bitfeild & ~VOXEL_Active) != p.rom) continue;
            v.header.Bitfeild = (v.header.Bitfeild & VOXEL_Active) | p.now;
            changed++;
            continue;
        }
        u16& f = p.field == kOpenFlag ? v.container.openFlag : p.field == kExplodeFlag ? v.container.explodeFlag
                 : p.field == kFlagB ? v.header.flagB : v.header.flagC;
        if (f != p.rom) continue;   // not the ROM's value (or fixed already)
        f = p.now;
        changed++;
    }
    changed += Port_CartAddObjects(index, map);   // U33 (Q36): CART TRAVEL's cart and carter in a town cell (with the row on)
    return changed;
}

namespace {
const u16 kGivenFlags[] = {4990, 4989, 4988, 4987, 4986, 4985, 4984, 4982, 4981};   // (B26: 4990-4987; E05: 4986-4982; U13: 4981)
} // namespace
int Port_MapPatchFlagCount() { return (int)(sizeof kGivenFlags / sizeof kGivenFlags[0]); }
u16 Port_MapPatchFlag(int i) { return i >= 0 && i < Port_MapPatchFlagCount() ? kGivenFlags[i] : 0; }
