// The turn order in combat.
// Code: src/combat/Turn.cpp

#pragma once

#include "combat/CombatEntity.h"

// The turn order of one combat round.
struct CombatTurn_s {
    u8 count;       // turns in this round
    u8 current;     // whose turn it is (index into order)
    u8 pad2[2];
    u32 oddRound;   // flips every round; "slow" fighters act only when it is set
    u8 *order;      // combat entity index for each turn (heap)
};

//redo as class? FinishTurn seems the only odd one out.
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatTurn {
    static void FreeArray(CombatTurn_s* turn);
    static void Init(CombatTurn_s* turn);
    static void FinishTurn(CombatEntity* ent);
    static bool EndRound(CombatTurn_s* turn);
    static void PartyDead(CombatTurn_s* turn);
    static void EnemiesDead(CombatTurn_s* turn);
    static void CountFighters(CombatTurn_s* turn);
    static bool IsBattleOver(CombatTurn_s* turn);
    static void StartTurn(CombatTurn_s* turn, CombatEntity *ent, u8 index);
    static void NextTurn(CombatTurn_s* turn);
    static void ClearShownDamage(CombatTurn_s* turn);
};