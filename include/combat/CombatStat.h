// The numbers that float up over fighters in combat (damage, healing).
// Code: src/combat/visuals/StatIndicator.cpp

#pragma once

#include "engine/PlaneObj.h"
#include "gameclasses/PlayerData.h"

struct CombatStatIndicatorHandler {
    Borg1Header *borg1Digits[10];
    PlaneObj *Indicators;
    u8 *array;
    u8 index;
    u8 pad[3];
};

extern CombatStatIndicatorHandler combatStatIndicatorDat;

#define MAXSTATDIGITS 16
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatStatIndicator {
static void Init(void);
static u32 AddItem(playerData *actor,int type,int num); // (int: the ROM uses num unextended)
static Gfx * Tick(Gfx *g,int delta);
static void Free(void);
};