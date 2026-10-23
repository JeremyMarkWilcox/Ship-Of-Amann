// Wandering: people and monsters walking around on their own.
// Code: src/world/Wander.cpp

#pragma once

#include "gameclasses/PlayerData.h"

struct Wanderer {
    playerData *playerDat;
    vec2f start_position;
    float wanderRadius;
    float randVal;
    float nodeswapChance;
    u16 timer;
    u16 voxFlag;
    u16 noderelA;
    u16 noderelB;
    s16 isActive;
    s16 index;
    float percepDefault;//used when nearby player is idle. effected by stealth skill
    float percepSneak;//used when nearby player is in sneak state. effected by stealth skill
    float precepWalk;//used when nearby player is in walk state
    float perecpRun;//used when nearby player is in run state
    float percepMax;
    u16 flags;
    s16 perceptionsSet;
    s16 moveType; // 0: stand (dialogue NPC), 1: chase, 2: flee (s16 in the ROM: lh)
    s16 chasing; // chasing the player (s16 in the ROM: lh)
    vec2f position;
    float size;
    int MapTally;
    u16 VoxelIndex;

};

struct WanderManager {
    Wanderer *wanderSubstructs;
    s16 wandererIndicies[39];
    s16 wanderers; //s16 in the ROM (indexes are sign-extended)
    s16 wanderersmax;
    u16 initalized;
};

extern u16 enemyHostileFlag; // false: wanderers don't start battles
float sneak_value(float point8);
Wanderer * findWandererFromPlayerName(u16 playerID); // u16: callers pass playerData.ID unextended (lhu)
void GetActorPosOnWholeMap(playerData **actor,vec3f *out);
void WanderHead(WanderManager *wander,s16 size);
void FreeWanderHead(WanderManager *wander);
void look_for_monsterparties(WanderManager *wander,Borg9Data *map,s32 mapTally,u8 zone);
Wanderer * AllocWanderer(WanderManager *wander,u16 voxIndex,s32 mapTally,u8 zone); // returns the new wanderer (Rev 1)
void FreeWanderer(WanderManager *wander,Wanderer *w);
void FreeWandererFromZone(WanderManager *wander,s32 mapTally);
void FreeAllWanderers(WanderManager *wander);
playerData * FreeWandererKeepActor(WanderManager *wander,Wanderer *w);
void WanderGetNextNode(WanderManager *wander,Wanderer *w,s16 node);
void WanderToSiblingNode(WanderManager *wander,Wanderer *w);
void WanderMoveToNode(Wanderer *w);
void WanderSubstruct_setFlag1(Wanderer *w);
void WanderTick(WanderManager *wander,s16 delta);
