// Combat targets: choosing who an attack or spell hits.
// Code: src/combat/grid/Targets.cpp

#pragma once

#include "combat/CombatEntity.h"

// Choosing targets for an attack or a spell (gCombatP->substruct2[2]).
struct CombatSubstructB {
    int canTarget[18];  // per combat entity: may be targeted
    int chosen[18];     // per combat entity: is targeted now
    u8 order[18];       // the possible targets, in cursor order
    u8 forSpells;       // 0: weapon targets, else spell targets
    u8 targetCount;     // number of possible targets
    u8 chosenCount;     // number of chosen targets
    u8 maxChosen;       // how many targets may be chosen
    u8 cursor;          // entity under the cursor
    u8 cursorPos;       // its place in order[]
};



void giveCameratoThisPlayer(u8 index);

//combine into class methods?
//Definitely rename once better understood.

void init_combat_substruct2(CombatSubstructB *sub, s8 forSpells);
void NOOP_80072228(CombatSubstructB *sub);
void clear_substruct2_arrayB(CombatSubstructB *sub);
void clear_ArrayA(CombatSubstructB *sub);
void clear_combat_substruc2(CombatSubstructB *sub);
bool Targets_Choose(CombatSubstructB *sub, u8 index);
bool clear_arrayB_entry(CombatSubstructB *sub, u8 index);
void Targets_ChooseInOrder(CombatSubstructB *sub);
void Targets_Start(CombatSubstructB *sub, CombatEntity *ent);
void Targets_FindWeapon(CombatSubstructB *sub, CombatEntity *ent);
void Targets_FindSpell(CombatSubstructB *sub, CombatEntity *ent);
void Targets_MenuWeapon(CombatSubstructB *sub, CombatEntity *ent);
void Targets_MenuWeaponMarker(CombatSubstructB *sub, CombatEntity *ent);
void Targets_MenuSpell(CombatSubstructB *sub, CombatEntity *ent);
void ofunc_NOOP(void);
void Targets_MoveCursor(CombatSubstructB *sub, s8 step);
void Targets_MoveCursorMarker(CombatSubstructB *sub, s8 step);
void Targets_MoveCursorSingle(CombatSubstructB *sub, s8 step);
void Targets_DoNothing(void);
void Targets_SortForCursor(CombatSubstructB *sub, CombatEntity* ent);
void Targets_MarkActor(CombatSubstructB *sub, u8 index);
bool Targets_StepCursor(CombatSubstructB *sub, s8 step);
void Targets_ChooseNearest(CombatSubstructB *sub, CombatEntity* ent);
bool Targets_SetCursor(CombatSubstructB *sub, s32 index);
bool Targets_SetCursorSingle(CombatSubstructB *sub,CombatEntity *ent,s32 index);
bool Targets_MoveChosen(CombatSubstructB *sub, s32 index);


