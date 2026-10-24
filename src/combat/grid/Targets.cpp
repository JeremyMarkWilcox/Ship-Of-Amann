// =============================================================================
// Combat: choosing targets (CombatSubstructB, gCombatP->substruct2[2])
//
// When a fighter attacks or casts a spell, this code finds who can be
// targeted (canTarget), keeps them in the order the target cursor walks
// through them (order: the ones in front first, sorted by direction and
// distance), and remembers who is chosen (chosen). One copy is for weapons
// and one for spells (forSpells). The camera follows the cursor.
//
// Used by: the combat turn code (StartTurn), the combat menus and the AI.
//
// ROM: 0x69B10-0x6AC60 (Rev 1); yaml name "combat/arrayB"
// =============================================================================
// BUILD: combat/arrayB 69b10   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/substructB.h"

// gGlobals.combatActors[i], through a pointer to gGlobals.combatBytes (see
// CombatBlock in CombatStruct.h).
#define COMBAT_ACTOR(state, i) (((CombatBlock*)(state))->combatActors[i])

// Combat entity number i.
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// Point the camera at combat actor `index`.
void giveCameratoThisPlayer(u8 index) {
    if (gGlobals.combatActors[index]) GiveCameraToPlayer(gGlobals.combatActors[index]);
}

// Set up an empty target list (forSpells: weapon or spell targets).
void init_combat_substruct2(CombatSubstructB* sub, s8 forSpells) {
    sub->forSpells = forSpells;
    clear_combat_substruc2(sub);
}

// Does nothing.
void NOOP_80072228(CombatSubstructB* sub) {}

// Unchoose every target.
void clear_substruct2_arrayB(CombatSubstructB* sub) {
    N64memset(sub->chosen, 0, gCombatP->EntCount * sizeof(int));
    sub->chosenCount = 0;
}

// Forget the possible targets.
void clear_ArrayA(CombatSubstructB* sub) {
    N64memset(sub->canTarget, 0, gCombatP->EntCount * sizeof(int));
}

// Clear everything.
void clear_combat_substruc2(CombatSubstructB* sub) {
    sub->cursor = 0;
    sub->targetCount = 0;
    sub->chosenCount = 0;
    sub->maxChosen = 0;
    sub->cursorPos = 0;
    N64memset(sub->canTarget, 0, gCombatP->EntCount * sizeof(int));
    N64memset(sub->chosen, 0, gCombatP->EntCount * sizeof(int));
    N64memset(sub->order, 0, gCombatP->EntCount);
}

// Choose entity `index` if it may be targeted, is not chosen yet and there
// is room. The first one chosen gets the cursor.
bool Targets_Choose(CombatSubstructB* sub, u8 index) {
    if (sub->chosenCount >= sub->maxChosen || !sub->canTarget[index]) return false;
    if (sub->chosen[index]) return false;
    if (sub->chosenCount == 0) sub->cursor = index;
    sub->chosen[index] = true;
    sub->chosenCount++;
    return true;
}

// Unchoose entity `index`. Returns true if it was chosen.
bool clear_arrayB_entry(CombatSubstructB* sub, u8 index) {
    if (!sub->chosen[index]) return false;
    sub->chosen[index] = false;
    sub->chosenCount--;
    return true;
}

// Choose possible targets in entity order until there are enough.
void Targets_ChooseInOrder(CombatSubstructB* sub) {
    if (sub->targetCount) {
        for (u8 i = 0; i < gCombatP->EntCount && sub->chosenCount < sub->maxChosen; i++) {
            if (sub->canTarget[i]) {
                sub->chosen[i] = true;
                sub->cursor = i;
                sub->chosenCount++;
            }
        }
    }
}

// Start choosing targets for fighter `ent` (weapon or spell, by forSpells).
void Targets_Start(CombatSubstructB* sub, CombatEntity* ent) {
    u8 oldCursor = sub->cursor;
    clear_combat_substruc2(sub);
    if (sub->forSpells == 0) {
        if (ent->AtkType == 0 && !ent->Flag89()) return;
        Targets_FindWeapon(sub, ent);
    }
    else {
        if (ent->charSheetP->spellSwitch == 0) return;
        Targets_FindSpell(sub, ent);
    }
    Targets_ChooseInOrder(sub);
    Targets_SetCursorSingle(sub, ent, oldCursor);
}

// Find who `ent` can attack with its weapon (one target).
void Targets_FindWeapon(CombatSubstructB* sub, CombatEntity* ent) {
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        if (ent->CanBeTargeted(CombatEnt(i), false)) {
            sub->canTarget[i] = true;
            sub->targetCount++;
        }
    }
    sub->maxChosen = 1;
}

// Find who `ent`'s spell can target, and how many it may hit.
void Targets_FindSpell(CombatSubstructB* sub, CombatEntity* ent) {
    for (u8 i = 0; i < gCombatP->EntCount; i++) {
        if (ent->AIShouldCastMagic(CombatEnt(i))) {
            sub->canTarget[i] = true;
            sub->targetCount++;
        }
    }
    sub->maxChosen = ent->GetSpellTargetCount();
    // (a spell for "everyone" may hit every possible target)
    if (sub->maxChosen == gCombatP->EntCount) sub->maxChosen = sub->targetCount;
}

// Weapon targets for the player's menu: order them and put the cursor on
// the last target (or the old cursor entity).
void Targets_MenuWeapon(CombatSubstructB* sub, CombatEntity* ent) {
    u8 oldCursor = sub->cursor;
    clear_combat_substruc2(sub);
    Targets_FindWeapon(sub, ent);
    if (sub->targetCount) {
        Targets_SortForCursor(sub, ent);
        if (Targets_SetCursor(sub, ent->TargetIndex)) giveCameratoThisPlayer(sub->cursor);
        else {
            Targets_SetCursor(sub, oldCursor);
            giveCameratoThisPlayer(sub->cursor);
        }
    }
}

// The same, and put the spell marker on the cursor.
void Targets_MenuWeaponMarker(CombatSubstructB* sub, CombatEntity* ent) {
    Targets_MenuWeapon(sub, ent);
    if (sub->targetCount) Targets_MarkActor(sub, sub->cursor);
}

// Spell targets for the player's menu.
void Targets_MenuSpell(CombatSubstructB* sub, CombatEntity* ent) {
    clear_combat_substruc2(sub);
    Targets_FindSpell(sub, ent);
    if (sub->targetCount) {
        if (ent->GetSpellTargetCount() > 1) {
            if (sub->targetCount < sub->maxChosen) Targets_ChooseInOrder(sub);
            else Targets_ChooseNearest(sub, ent);
        }
        else {
            Targets_SortForCursor(sub, ent);
            Targets_SetCursor(sub, ent->TargetIndex);
        }
    }
}

// Does nothing.
void ofunc_NOOP(void) {}

// Move the cursor by `step` and point the camera there.
void Targets_MoveCursor(CombatSubstructB* sub, s8 step) {
    if (sub->targetCount && gCombatP->current_Ent) {
        Targets_StepCursor(sub, step);
        giveCameratoThisPlayer(sub->cursor);
    }
}

// Move the cursor by `step` and put the spell marker there.
void Targets_MoveCursorMarker(CombatSubstructB* sub, s8 step) {
    if (sub->targetCount) {
        if (sub->targetCount > 1) Targets_StepCursor(sub, step);
        else Targets_ChooseInOrder(sub);
        Targets_MarkActor(sub, sub->cursor);
    }
}

// Move the cursor by `step` for a single-target spell.
void Targets_MoveCursorSingle(CombatSubstructB* sub, s8 step) {
    if (sub->targetCount && gCombatP->current_Ent &&
        gCombatP->current_Ent->GetSpellTargetCount() < 2 && sub->targetCount != 1) {
        Targets_StepCursor(sub, step);
        giveCameratoThisPlayer(sub->cursor);
    }
}

// Does nothing.
void Targets_DoNothing(void) {}

// Put the possible targets in cursor order, as seen from fighter `ent`:
// sorted into four groups (in front or behind, to one side or the other),
// each group sorted by angle; then front groups first. Choose the first.
void Targets_SortForCursor(CombatSubstructB* sub, CombatEntity* ent) {
    vec2f pos;         // where ent stands
    STACK_PAD(pos);
    vec2f ahead;       // a point in front of it
    STACK_PAD(ahead);
    vec2f other;       // a target
    STACK_PAD(other);
    float angle[4][14];  // per group: how far each target is turned away
    STACK_PAD(angle);
    u8 count[4];         // per group: number of targets
    STACK_PAD(count);
    u8 who[4][14];       // per group: the targets' entity numbers
    STACK_PAD(who);
    if (sub->targetCount == 1) {
        Targets_ChooseInOrder(sub);
        giveCameratoThisPlayer(sub->cursor);
        return;
    }
    u8* state = gGlobals.combatBytes;
    float side = 0.0f;
    playerData* actor = COMBAT_ACTOR(state, ent->index);
    Vec2Set(&pos, actor->collision.pos.x, actor->collision.pos.z);
    Vec2Set(&ahead, pos.x + actor->facing.x, pos.y + actor->facing.y);
    N64memset(count, 0, 4);
    if (sub->canTarget[ent->index]) {
        // ent itself goes first
        angle[0][0] = side;
        who[0][0] = ent->index;
        count[0]++;
    }
    u8 i;
    for (i = 0; i < gCombatP->EntCount; i++) {
        if (sub->canTarget[i] && i != ent->index) {
            actor = COMBAT_ACTOR(state, i);
            Vec2Set(&other, actor->collision.pos.x, actor->collision.pos.z);
            side = big_vec2_math_func(&pos, &ahead, &other);
            float front = three_vec2_proximities(&pos, &ahead, &other);
            u8 left = (side > 0.0f) ? 0 : 1;
            u8 behind = (front > 0.0f) ? 0 : 1;
            u8 group = behind | (left << 1);
            angle[group][count[group]] = (side > 0.0f) ? side : -side;
            who[group][count[group]] = i;
            count[group]++;
        }
    }
    // groups 0 and 1: largest first; groups 2 and 3: smallest first
    for (i = 0; i < 2; i++) {
        for (u8 a = 0; a < count[i]; a++) {
            for (u8 b = a; b < count[i]; b++) {
                if (!(angle[i][b] < angle[i][a])) {
                    float swapAngle = angle[i][b];
                    u8 swapWho = who[i][b];
                    angle[i][b] = angle[i][a];
                    who[i][b] = who[i][a];
                    angle[i][a] = swapAngle;
                    who[i][a] = swapWho;
                }
            }
        }
    }
    for (; i < 4; i++) {
        for (u8 a = 0; a < count[i]; a++) {
            for (u8 b = a; b < count[i]; b++) {
                if (!(angle[i][b] > angle[i][a])) {
                    float swapAngle = angle[i][b];
                    u8 swapWho = who[i][b];
                    angle[i][b] = angle[i][a];
                    who[i][b] = who[i][a];
                    angle[i][a] = swapAngle;
                    who[i][a] = swapWho;
                }
            }
        }
    }
    u8 n = 0;
    for (i = 0; i < count[0]; i++) sub->order[n++] = who[0][i];
    for (i = 0; i < count[2]; i++) sub->order[n++] = who[2][i];
    for (i = 0; i < count[3]; i++) sub->order[n++] = who[3][i];
    for (i = 0; i < count[1]; i++) sub->order[n++] = who[1][i];
    sub->cursorPos = 0;
    sub->cursor = sub->order[0];
    Targets_Choose(sub, sub->cursor);
    giveCameratoThisPlayer(sub->cursor);
}

// Put the spell marker on combat actor `index`.
void Targets_MarkActor(CombatSubstructB* sub, u8 index) {
    playerData* actor = gGlobals.combatActors[index];
    if (actor) {
        gCombatP->SpellMarkerPos.x = actor->collision.pos.x;
        gCombatP->SpellMarkerPos.y = actor->collision.pos.z;
    }
}

// Move the cursor `step` places along order[] (wrapping around) and choose
// that target instead.
bool Targets_StepCursor(CombatSubstructB* sub, s8 step) {
    if (sub->targetCount != 1) {
        clear_arrayB_entry(sub, sub->cursor);
        s32 pos = sub->cursorPos;
        pos += step;
        if (pos < 0) {
            s16 last = sub->targetCount - 1;   // written this way to match the original: last in its own s16
            pos = last;
        } else if (pos >= sub->targetCount) pos = 0;
        sub->cursor = sub->order[pos];
        bool ok = Targets_Choose(sub, sub->cursor);
        sub->cursorPos = pos;
        return ok;
    }
    return true;
}

// Choose the possible targets nearest to `ent` (for spells that hit more
// than one).
void Targets_ChooseNearest(CombatSubstructB* sub, CombatEntity* ent) {
    vec2f pos;
    STACK_PAD(pos);
    u8 who[18];
    STACK_PAD(who);
    float distance[16];
    STACK_PAD(distance);
    vec2f other;
    STACK_PAD(other);
    playerData* actor = gGlobals.combatActors[ent->index];
    if (actor == NULL) return;
    Vec2Set(&pos, actor->collision.pos.x, actor->collision.pos.z);
    u8 n = 0;
    u8 i = 0;   // (set twice, written this way to match the original: i starts as a copy of n)
    for (i = 0; i < gCombatP->EntCount; i++) {
        if (sub->canTarget[i]) {
            playerData* target = gGlobals.combatActors[i];
            if (target) {
                Vec2Set(&other, target->collision.pos.x, target->collision.pos.z);
                distance[n] = Vec2Dist(&other, &pos);
                who[n] = i;
                n++;
            }
        }
    }
    // sort by distance, nearest first
    for (i = 0; i < n; i++) {
        for (u8 j = i + 1; j < n; j++) {
            if (!(distance[j] > distance[i])) {   // (j first: the ROM loads distance[j] first)
                float swapDistance = distance[j];
                u8 swapWho = who[j];
                distance[j] = distance[i];
                who[j] = who[i];
                distance[i] = swapDistance;
                who[i] = swapWho;
            }
        }
    }
    for (i = 0; i < sub->maxChosen && i < n; i++) {
        sub->chosenCount++;
        sub->chosen[who[i]] = true;
    }
}

// Put the cursor on entity `index` if it may be targeted (choosing it
// instead of the old cursor target). Returns false if it may not.
bool Targets_SetCursor(CombatSubstructB* sub, s32 index) {
    if (index < 0 || sub->canTarget[index] == 0) return false;
    if (sub->chosen[index] == 0) {
        clear_arrayB_entry(sub, sub->cursor);
        u32 pos;
        for (pos = 0; pos < sub->targetCount && sub->order[pos] != index; pos++) {}
        sub->cursorPos = pos;
        sub->cursor = index;
        Targets_Choose(sub, sub->cursor);
    }
    return true;
}

// For one-target choices: put the cursor on ent's last target, or else on
// entity `index`.
bool Targets_SetCursorSingle(CombatSubstructB* sub, CombatEntity* ent, s32 index) {
    bool ok = sub->maxChosen < 2;
    if (ok) {
        ok = Targets_MoveChosen(sub, ent->TargetIndex);
        if (!ok) ok = Targets_MoveChosen(sub, index);
    }
    return ok;
}

// Move the one chosen target to entity `index` if it may be targeted.
bool Targets_MoveChosen(CombatSubstructB* sub, s32 index) {
    if (index < 0) return false;
    if (sub->canTarget[index] == 0) return false;
    if (index != sub->cursor) {
        clear_arrayB_entry(sub, sub->cursor);
        sub->cursor = index;
        Targets_Choose(sub, sub->cursor);
    }
    return true;
}
