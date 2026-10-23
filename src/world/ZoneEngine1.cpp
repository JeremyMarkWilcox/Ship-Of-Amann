// =============================================================================
// World: using map objects (the A button)
//
// When the player presses A while walking around, obj_ref_func looks for the
// map objects ("voxels": chests, doors, ladders, people, ...) the player is
// touching, picks the best one and uses it:
//   - only active objects that can be used and are near the player count
//     (Voxel_CheckProc decides)
//   - a person or monster group the player is standing next to counts too
//     (FindUsableWanderer)
//   - with several candidates, the best one is close and in front of the
//     player (distance and facing direction both give points)
// Using a chest or a door also starts the player's matching animation.
//
// Used by: the walking game state (gametrek: A button).
//
// ROM: 0x5080-0x56C0 (Rev 1)
// =============================================================================
// BUILD: ZoneEngine1 5080   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "world/vobjects.h"
#include "game/game.h"
#include "world/wander.h"
#include "engine/collision/collide.h"
#include "world/ZoneEngine.h"

#define MAX_CANDIDATES 16

// The wanderer (person or monster group) the player stands next to, if the
// player may use it. Returns its map object's index, or -1 (0xFFFF).
u16 FindUsableWanderer(Wanderer** found) {
    playerData* player = gPlayer;
    *found = NULL;
    if (player == NULL || player->index == -1) return -1;
    playerData* actor = &PHANDLE.combatActors[player->index];
    if (actor->state == 0) return -1;
    Wanderer* wanderer = findWandererFromPlayerName(actor->ID);
    if (wanderer == NULL) return -1;
    voxelObject* vox = &gGlobals.gameVars.borg9DatPointer->voxelObjs[wanderer->VoxelIndex];
    if (vox == NULL) return -1;
    if (actor->scaleRad + player->scaleRad + 0.5f < player->nearestDist) return -1;
    if (!Voxel_CheckProc(vox, gPlayer)) return -1;
    u16 voxIndex = wanderer->VoxelIndex;
    *found = wanderer;
    return voxIndex;
}

// Distance from a map object to a point. For a monster group it is the
// distance the player already measured to it (nearestDist).
float func_checking_monsterparty(voxelObject* v, vec3f* pos) {
    float distance;
    if (v->header.type == VOXEL_MonsterParty) distance = gPlayer->nearestDist;
    else distance = Vec3Dist(&v->header.pos, pos);
    return distance;
}

// Where a map object is on the ground (x, z). A monster group is where its
// leader stands.
void Voxel_Get2DPos(voxelObject* v, vec2f* pos) {
    Vec2Set(pos, v->header.pos.x, v->header.pos.z);
    if (v->header.type == VOXEL_MonsterParty && gPlayer != NULL && gPlayer->index != -1) {
        playerData* actor = &PHANDLE.combatActors[gPlayer->index];
        Vec2Set(pos, actor->collision.pos.x, actor->collision.pos.z);
    }
}

// The A button: find the map object the player means and use it.
void obj_ref_func(void) {
    if (gGlobals.screenFadeMode) return;
    if (check_some_toggle()) return;
    playerData* player = gPlayer;
    if (player == NULL) return;
    Borg9Data* map = gGlobals.gameVars.borg9DatPointer;
    if (map == NULL) return;

    vec3f* playerPos = &player->collision.pos;
    s16 zoneX = 0;
    s16 zoneZ = 0;
    getZonePositionShorts(map, playerPos, &zoneX, &zoneZ);
    CollideSection* section = getCollideSection(map, zoneX, zoneZ);
    if (section == NULL) return;
    u16 count = 0;
    u32 i;   // one counter for all the loops below

    u16 candidates[MAX_CANDIDATES * 2];
    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them.)
    vec2f playerPos2d;
    char slotPadding1[64 - sizeof(vec2f)];
    vec2f toPlayer;
    char slotPadding2[64 - sizeof(vec2f)];
    vec2f voxPos;
    char slotPadding3[64 - sizeof(vec2f)];
    Wanderer* wanderer;

    // A wanderer next to the player, at about the same height?
    u16 index = FindUsableWanderer(&wanderer);
    if (index != 0xFFFF) {
        vec3f* myPos = &gPlayer->collision.pos;
        vec3f* theirPos = &wanderer->playerDat->collision.pos;
        if (!(map->voxelObjs[index].monster.flags & 4)) {
            float height = myPos->y - theirPos->y;
            if ((height > 0 ? height : -height) < 2.0f) {
                count = 1;
                candidates[0] = index;
            }
        }
    }
    // The map objects of this part of the map that the player may use.
    for (i = 0; i < section->voxelSceneCount; i++) {
        if (count == MAX_CANDIDATES) continue;
        u16 vi = section->voxelIndecies[i];
        voxelObject* vox = &map->voxelObjs[vi];
        u16 flags = vox->header.Bitfeild;
        if (flags & VOXEL_Tangible) continue;
        if (!(flags & VOXEL_Active)) continue;
        if (vox->header.timestamp > gGlobals.ticker) continue;   // not yet
        if (Voxel_CheckProc(vox, player)) candidates[count++] = vi;
    }
    if (count == 0) return;

    if (count == 1) {   // only one: use it
        voxelObject* vox = &map->voxelObjs[candidates[0]];
        if (vox->header.type == VOXEL_Teleporter) retailTpFlag = 1;
        run_voxelFuncs0(vox, candidates[0], 0);
        return;
    }

    // Several: score them by distance and by direction, and use the best.
    Vec2Set(&playerPos2d, playerPos->x, playerPos->z);
    float farthest = 0.0f;
    for (i = 0; i < count; i++) {
        voxelObject* vox = &map->voxelObjs[candidates[i]];
        if (vox == NULL) continue;
        float distance = func_checking_monsterparty(vox, playerPos);
        if (!(distance < farthest)) farthest = distance;
    }
    float bestScore = 0.0f;
    voxelObject* best = NULL;
    u16 bestIndex = 0x7FFF;
    for (i = 0; i < count; i++) {
        voxelObject* vox = &map->voxelObjs[candidates[i]];
        if (vox == NULL) continue;
        float distance = func_checking_monsterparty(vox, playerPos);
        float closeness = (farthest - distance) / farthest;     // 0..1: closer is better
        Voxel_Get2DPos(vox, &voxPos);
        Vec2Sub(&toPlayer, &playerPos2d, &voxPos);
        Vec2Normalize(&toPlayer);
        // plus 0..1: in front is better
        float score = closeness + (Vec2Dot(&toPlayer, &player->facing) + 1.0f) * 0.5f;
        if (!(score < bestScore)) {
            best = vox;
            bestIndex = candidates[i];
            bestScore = score;
        }
    }
    if (best == NULL) return;
    if (best->header.type == VOXEL_Teleporter) retailTpFlag = 1;
    run_voxelFuncs0(best, bestIndex, 0);
    if (best->header.type == VOXEL_Container) player->ani_type = AniType_11;
    if (best->header.type == VOXEL_Teleporter) player->ani_type = AniType_19;
}
