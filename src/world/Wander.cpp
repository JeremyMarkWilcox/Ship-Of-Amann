// =============================================================================
// Wanderers: monsters and NPCs that roam a map
//
// A map's "monster party" objects become wanderers when the map loads. Each
// wanderer is an actor that walks between "wander nodes" (points on the
// map), notices the player depending on distance, the player's movement
// and stealth, and then chases the player into a battle (or keeps away).
// (The original file name was ./src/wander.cpp.)
//
// Used by: the zone engine (loading and freeing map chunks), the game's
// trek state (WanderTick every frame), dialogue (a wanderer by actor id).
//
// ROM: 0xF720-0x10990 (Rev 1)
// =============================================================================
// BUILD: wander f720

#include "globals.h"
#include "include_rom.h"
#include "world/wander.h"
#include "world/voxelChart.h"
#include "world/ZoneEngine.h"
#include "engine/heapN64.h"
#include "engine/crash.h"
#include "game/game.h" // PORT: declares isPaused, FadeToTrekState (used here)
#include "port/tools.h" // PORT (the cell tour): Port_ToolsNoBattles

#define FILENAME "./src/wander.cpp"

// How hard the party is to notice: 1.0 with no stealth, down to 1.0 - factor
// for the party's best sneaker.
float sneak_value(float factor) {
    Party *party = PARTY;
    u8 index;
    if (!party || (index = party->GetMostSkilledMember(SKILL_Stealth)) == 0xFF || !party->Members[index])
        return 0.0f;
    f32 skill = party->Members[index]->Skills->getModdedSkill(SKILL_Stealth) / 10.0f;
    if (skill > 1.0f) skill = 1.0f;
    return 1.0f - skill * factor;
}

// The wanderer that moves the actor with this id.
Wanderer *findWandererFromPlayerName(u16 playerID) {
    char text[64];
    for (u16 i = 0; i < gGlobals.wander.wanderersmax; i++) {
        Wanderer *w = &gGlobals.wander.wanderSubstructs[i];
        if (w->isActive && w->playerDat && (s16)w->playerDat->ID == playerID) return w;
    }
    sprintf(text, "Wanderer Not Found\nPlayerName: %d\n", playerID);
    CRASH("FindWandererFromPlayerName", text);
    return NULL;
}

// An actor's position on the whole loaded map (its own map cell added).
void GetActorPosOnWholeMap(playerData **actor, vec3f *out) {
    vec2f cell;
    STACK_PAD(cell);
    Vec3Copy(&(*actor)->collision.pos, out);
    MapCellOffset((*actor)->zoneDatByte, &cell);
    out->x += cell.x;
    out->z += cell.y;
}

// Set up room for "size" wanderers.
void WanderHead(WanderManager *wander, s16 size) {
    wander->initalized = true;
    wander->wanderersmax = size;
    ALLOCS(wander->wanderSubstructs, wander->wanderersmax * sizeof(Wanderer), 170);
    N64memset(wander->wanderSubstructs, 0, wander->wanderersmax * sizeof(Wanderer));
    for (s16 i = 0; i < wander->wanderersmax; i++) {
        wander->wandererIndicies[i] = i;
        wander->wanderSubstructs[i].index = i;
    }
    wander->wanderers = 0;
}

// Free all wanderers and their room.
void FreeWanderHead(WanderManager *wander) {
    wander->initalized = false;
    FreeAllWanderers(wander);
    HFREE(wander->wanderSubstructs, 212);
    // PORT (the battle tour, BT-02): the list is gone; the ROM kept the pointer and the count, and a battle's end
    // (clear_combat_func -> FreeZoneEngine -> FreeWandererFromZone) walked the freed list: when the heap had put the
    // battle's actors over it, a stale "active" wanderer of the battlefield's zone freed garbage ("FreePlayer: Invalid
    // Free"). With no list the walk does nothing.
    wander->wanderSubstructs = NULL;
    wander->wanderersmax = 0;
}

// Make a wanderer for every active monster party on a map chunk.
void look_for_monsterparties(WanderManager *wander, Borg9Data *map, s32 mapTally, u8 zone) {
    if (gGlobals.gameStateA != GameStateA_Dialog && gGlobals.gameVars.gamemodeType != GameMode_Title) {
        for (s16 i = 0; i < map->voxelObjCount; i++) {
            if (map->voxelObjs[i].header.type == VOXEL_MonsterParty) {
                if (map->voxelObjs[i].header.Bitfeild & VOXEL_Active) {
                    if (!some_monsterparty_checker(i, gGlobals.gameVars.mapDatA, gGlobals.gameVars.mapShort1,
                                                   gGlobals.gameVars.mapShort2, zone, VOXEL_MonsterParty)) {
                        // PORT FIX: no room for one more (the original wrote past its list and stopped; up to 37 of 39 seen)
                        if (wander->wanderers >= wander->wanderersmax || PHANDLE.playerCount >= PHANDLE.max_player) return;
                        AllocWanderer(wander, i, mapTally, zone);
                    }
                }
            }
        }
    }
}

// Make a wanderer (and its actor) for monster party object "voxIndex".
Wanderer *AllocWanderer(WanderManager *wander, u16 voxIndex, s32 mapTally, u8 zone) {
    Borg9Data *map = GetCollisionZone(zone);
    Wanderer *w = &wander->wanderSubstructs[wander->wandererIndicies[wander->wanderers++]];
    voxelObject *vox = &map->voxelObjs[voxIndex];
    u16 index = w->index;
    CLEAR(w);
    w->index = index;
    vox->monster.wandererIndex = index;
    w->isActive = true;
    w->VoxelIndex = voxIndex;
    w->moveType = 1;
    if (vox->monster.borg_13) w->moveType = 0;
    w->MapTally = mapTally;
    w->playerDat = Actor::AllocPlayer(gEntityDB->GetCollideRadius(vox->monster.entityID),
                                      w->start_position.x, 0.0f, w->start_position.y,
                                      gEntityDB->GetBorg7(vox->monster.entityID));
    w->playerDat->ent_ID = vox->monster.entityID;
    w->playerDat->zoneDatByte = zone;
    w->playerDat->collision.flags |= CSPHERE_NoTriggers;
    f32 scale = gEntityDB->GetScale(vox->monster.entityID);
    w->playerDat->scale = scale;
    w->playerDat->scaleRad = scale * w->playerDat->collision.radius;
    w->playerDat->Ent_index = GETINDEX(vox->monster.entityID);
    if (vox->monster.borg_13 == 0)
        w->playerDat->rangerWarrior = PARTY->SetWandererVal(vox->monster.maxsize);
    WanderGetNextNode(wander, w, vox->monster.wanderNode);
    w->position.x = vox->header.pos.x;
    w->position.y = vox->header.pos.z;
    w->size = vox->header.size;
    w->playerDat->collision.pos.x = w->position.x;
    w->playerDat->collision.pos.z = w->position.y;
    Actor::CheckCollision(w->playerDat, vox->header.pos.y, 1, 0);
    if ((w->voxFlag ^ WANDER_MOVE) & WANDER_MOVE) CRASH("AllocWanderer", "Home Node not WANDER_MOVE\n");
    WanderMoveToNode(w);
    return w;
}

// (Matches except that symbol_addrs.rev1.txt names 0x8000F130 "Actor::FreePlayer":
// that address is this function; the real Actor::FreePlayer is 0x800145E0.)
// Free one wanderer and its actor.
void FreeWanderer(WanderManager *wander, Wanderer *w) {
    if (w->playerDat) {
        Actor::FreePlayer(w->playerDat);
        w->playerDat = NULL;
    }
    w->isActive = false;
    wander->wanderers--;
    wander->wandererIndicies[wander->wanderers] = w->index;
}

// Free the wanderers of one map chunk.
void FreeWandererFromZone(WanderManager *wander, s32 mapTally) {
    for (s16 i = 0; i < wander->wanderersmax; i++) {
        if (wander->wanderSubstructs[i].isActive && wander->wanderSubstructs[i].MapTally == mapTally)
            FreeWanderer(wander, &wander->wanderSubstructs[i]);
    }
}

// Free all wanderers.
void FreeAllWanderers(WanderManager *wander) {
    for (s16 i = 0; i < wander->wanderersmax; i++) {
        if (wander->wanderSubstructs[i].isActive) FreeWanderer(wander, &wander->wanderSubstructs[i]);
    }
}

// Free a wanderer but keep its actor, and return the actor.
playerData *FreeWandererKeepActor(WanderManager *wander, Wanderer *w) {
    playerData *actor = w->playerDat;
    w->playerDat = NULL;
    FreeWanderer(wander, w);
    return actor;
}

// Read wander node "node" into the wanderer (where to go next and how).
void WanderGetNextNode(WanderManager *wander, Wanderer *w, s16 node) {
    Borg9Data *map = GetCollisionZone(w->playerDat->zoneDatByte);
    // the wanderer's fields start_position..noderelB are laid out like the
    // first 28 bytes of a wander node (position, radius, ..., siblings)
    memcpy(&w->start_position, &map->voxelObjs[node].wander, 28);   // PORT: was GCC's __builtin_memcpy
    // the node's own position is where to go
    voxelObject *objects = map->voxelObjs;
    w->start_position.x = objects[node].header.pos.x;
    w->start_position.y = objects[node].header.pos.z;
    if (w->voxFlag & WANDER_ROTATE) {
        // only turn: make start_position the direction to face
        vec2f here;
        STACK_PAD(here);
        here.x = w->playerDat->collision.pos.x;
        here.y = w->playerDat->collision.pos.z;
        Vec2Sub(&w->start_position, &here, &w->start_position);
        Vec2Normalize(&w->start_position);
    }
}

// Go on to one of the two sibling nodes, to a random spot near it.
void WanderToSiblingNode(WanderManager *wander, Wanderer *w) {
    s16 node = w->noderelA;
    if (RAND.GetFloat0ToX(1.0f) < w->nodeswapChance) node = w->noderelB;
    WanderGetNextNode(wander, w, node);
    if (w->voxFlag & WANDER_MOVE) {
        f32 angle = RAND.GetFloat0ToX(6.283186f);
        f32 dist = RAND.GetFloat0ToX(w->randVal);
        w->start_position.x += __sinf(angle) * dist;
        w->start_position.y += __cosf(angle) * dist;
    }
}

// Send the wanderer's actor towards its node (or turn it).
void WanderMoveToNode(Wanderer *w) {
    Borg9Data *map = GetCollisionZone(w->playerDat->zoneDatByte);
    w->flags &= ~1;
    voxelObject *vox = &map->voxelObjs[w->VoxelIndex];
    if (w->voxFlag & WANDER_MOVE) {
        vec2f here;
        STACK_PAD(here);
        here.x = w->playerDat->collision.pos.x;
        here.y = w->playerDat->collision.pos.z;
        if (Vec2Dist(&here, &w->start_position) > w->wanderRadius)
            Actor::SetAiDest(w->playerDat, w->start_position.x, w->start_position.y, w->wanderRadius,
                             vox->monster.flags & 2);
    }
    if (w->voxFlag & WANDER_ROTATE)
        Actor::SetFacing(w->playerDat, w->start_position.x, w->start_position.y);
}

// Mark the wanderer as busy (flag 1).
void WanderSubstruct_setFlag1(Wanderer *w) {
    w->flags |= 1;
}

// Every frame: let each wanderer notice the player (distance, the player's
// movement and stealth, fog), chase or flee, start a battle when it reaches
// the player, or else walk on to its next node.
void WanderTick(WanderManager *wander, s16 delta) {
    vec2f flat;
    STACK_PAD(flat);
    vec2f home;
    STACK_PAD(home);
    vec3f eyes;       // the wanderer's position, moved back along its facing
    STACK_PAD(eyes);
    vec3f playerPos;  // the player's position in the wanderer's map cell
    STACK_PAD(playerPos);
    vec3f from;
    STACK_PAD(from);
    vec3f to;
    STACK_PAD(to);
    playerData *player = gPlayer;
    playerData *actor;
    f32 sneak = sneak_value(0.8f);
    u8 found = false;

    if (gGlobals.screenFadeMode != ScreenFade_None || isPaused() ||
        gGlobals.playerCharStruct.gameStateB != GameStateB_3 || WHANDLE->GetTail())
        return;
    for (s16 i = 0; i < wander->wanderersmax; i++) {
        Wanderer *w = &wander->wanderSubstructs[i];
        if (!w->isActive) continue;
        Borg9Data *map = GetCollisionZone(w->playerDat->zoneDatByte);
        voxelObject *vox = &map->voxelObjs[w->VoxelIndex];
        f32 perception = gEntityDB->GetPerception(vox->monster.entityID);
        f32 perception2 = perception + perception;
        // how close it must be to start a battle
        // (written this way to match the original: a variable, so the compiler keeps
        // the constant out of the loop like the ROM does)
        f32 battleRange = 7.0f;
        Vec3Copy(&player->collision.pos, &playerPos);
        if (w->playerDat->zoneDatByte != ZoneCenter)
            Actor::SubPosOnLoadedMap(w->playerDat->zoneDatByte, &playerPos);
        w->timer -= delta;
        Actor::GetPosOnLoadedMap(w->playerDat, &eyes);
        f32 playerDist = Vec3Dist(&eyes, &player->collision.pos);
        eyes.x -= w->playerDat->facing.x * perception * 0.3;
        eyes.z -= w->playerDat->facing.y * perception * 0.3;
        f32 seenDist = Vec3Dist(&eyes, &player->collision.pos);
        Vec2Set(&flat, w->playerDat->collision.pos.x, w->playerDat->collision.pos.z);
        f32 wandererFromHome = Vec2Dist(&w->position, &flat);
        Vec2Copy(&w->position, &home);
        Actor::AddPosOnLoadedMap(w->playerDat->zoneDatByte, &home);
        Vec2Set(&flat, player->collision.pos.x, player->collision.pos.z);
        f32 playerFromHome = Vec2Dist(&w->position, &flat);

        if (seenDist <= perception2 && !w->perceptionsSet) {
            // how far it sees each kind of movement (less in fog, less vs. stealth)
            f32 sight = perception * (1.0 - gGlobals.gameVars.weather.fogTime * 0.75);
            w->perceptionsSet = true;
            w->precepWalk = sight;
            w->percepMax = sight * 2.0;
            w->perecpRun = sight * 1.5;
            w->percepSneak = sight * 0.6 * sneak;
            w->percepDefault = sight * 0.55 * sneak;
        }
        if (((w->percepMax <= seenDist || (w->size <= wandererFromHome && w->size <= playerFromHome)) &&
             w->chasing) ||
            (perception2 <= seenDist && w->perceptionsSet)) {
            // lost the player, or both are far from home: give up the chase
            if (w->size <= wandererFromHome && w->size <= playerFromHome) {
                Actor::ResetMoveQueue(w->playerDat);
                w->timer = 300;
                w->voxFlag |= WANDER_4;
            } else if (w->chasing) WanderMoveToNode(w);
            w->perceptionsSet = false;
            if (w->percepMax <= seenDist || w->size + 2.0f <= wandererFromHome) w->chasing = false;
        }
        if (w->moveType != 0) {
            if (wandererFromHome <= w->size && !(w->flags & 1)) {
                // does it notice the player? (depends on how the player moves)
                EncounterDat *enc = &gGlobals.encounterDat;
                switch (player->ani_type) {
                    default:
                        if (w->percepDefault >= seenDist) {
                            found = true;
                            enc->aniByte = EncountAni_Default;
                        }
                        break;
                    case AniType_Sneak:
                        if (w->percepSneak >= seenDist) {
                            found = true;
                            enc->aniByte = EncountAni_Sneak;
                        }
                        break;
                    case AniType_Walk:
                        if (w->precepWalk >= seenDist) {
                            found = true;
                            enc->aniByte = EncountAni_Walk;
                        }
                        break;
                    case AniType_Run:
                        if (w->perecpRun >= seenDist) {
                            found = true;
                            enc->aniByte = EncountAni_Run;
                        }
                        break;
                }
            }
        }
        if (w->moveType == 0) {
            // a standing NPC turns to face a close player
            if (playerDist < 3.0f) {
                actor = w->playerDat;
                actor->ani_type = 0;
                Actor::SetFacing(actor, actor->collision.pos.x - playerPos.x, actor->collision.pos.z - playerPos.z);
            }
        }
        // PORT (the cell tour): a script's `battles off`: no monster party notices or chases the player (port/tools.h)
        if (Port_ToolsNoBattles() && vox->monster.borg_13 == 0) found = w->chasing = false;
        if (found || w->chasing) {
            w->chasing = true;
            switch (w->moveType) {
                case 1:
                    // chase the player; touching starts the battle
                    Actor::SetAiDest(w->playerDat, playerPos.x, playerPos.z, 2.0f, 0);
                    if (playerDist < battleRange && enemyHostileFlag && vox->monster.borg_13 == 0) {
                        from = w->playerDat->collision.pos;
                        to = playerPos;
                        from.y += 1.0f;
                        to.y += 1.0f;
                        f32 height = from.y - to.y;
                        if (0.0f < height ? height < 3.0f : -height < 3.0f) {
                            if (!CheckCollision(map, &from, &to, 0.5f, NULL, NULL, 0)) {
                                gGlobals.encounterDat.collisionByte = 2;
                                battle_setup_func(vox, vox->header.flagB, w->VoxelIndex);
                                w->moveType = 0;
                                FadeToTrekState(GameStateB_2);
                            }
                        }
                    }
                    break;
                case 2:
                    // run away from the player
                    {
                        playerData *me = w->playerDat;
                        flat.x = playerPos.x - me->collision.pos.x;
                        flat.y = playerPos.z - me->collision.pos.z;
                    }
                    Vec2Normalize(&flat);
                    Vec2Scale(&flat, -1.0f);
                    {
                        playerData *me = w->playerDat;
                        flat.x += me->collision.pos.x;
                        // (written this way to match the original: a plain float store, which
                        // the compiler may move past the next pointer load; a vector-component
                        // store may not)
                        *(f32 *)&flat.y += me->collision.pos.z;
                    }
                    Actor::SetAiDest(w->playerDat, flat.x, flat.y, 1.0f, 0);
                    break;
            }
        } else {
            // not chasing: wander from node to node
            if (!(w->playerDat->flags & (ACTOR_CANMOVE | ACTOR_CANROTATE | ACTOR_40)) && (s16)w->timer <= 0) {
                if (w->voxFlag & WANDER_4) {
                    w->voxFlag &= ~WANDER_4;
                    WanderMoveToNode(w);
                } else {
                    WanderToSiblingNode(wander, w);
                    WanderMoveToNode(w);
                }
            }
        }
    }
}
