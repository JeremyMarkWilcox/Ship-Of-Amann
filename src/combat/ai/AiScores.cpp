// =============================================================================
// Combat AI: the list of scored choices
//
// While an enemy thinks about its turn, every possible action (a target, a
// place to move to, a spell...) goes into gAIScoreList with a score. The list
// is then sorted, and only the best-scored entries are kept.
//
// Used by: the combat AI (combat/ai).
//
// ROM: 0x5C910-0x5CBF0 (Rev 1); yaml name "combat/aiScores"
// =============================================================================
// BUILD: combat/aiScores 5c910

#include "globals.h"
#include "combat/CombatEntity.h"
#include "lib/quicksort.h"

#define FILENAME "../combatengine/aiscores.cpp"

// Sort order: higher score first.
// (written this way to match the original: both entries are copied to the stack first)
s32 CombatAIScore::SortFuncA(combat_aiscore* A, combat_aiscore* B) {
    combat_aiscore a = *A;
    STACK_PAD(a);
    combat_aiscore b = *B;
    STACK_PAD(b);
    if (a.spell_pri < b.spell_pri) return 1;
    if (b.spell_pri < a.spell_pri) return -1;
    return 0;
}

// Sort order: lower score first (copies on the stack as above).
s32 CombatAIScore::SortFuncB(combat_aiscore* A, combat_aiscore* B) {
    combat_aiscore a = *A;
    STACK_PAD(a);
    combat_aiscore b = *B;
    STACK_PAD(b);
    if (a.spell_pri > b.spell_pri) return 1;
    if (a.spell_pri < b.spell_pri) return -1;
    return 0;
}

// Start a new, empty list with room for `max` entries. (The numbers in the heap calls
// are the original source line numbers.)
void CombatAIScore::Reset(u16 max) {
    FREEPTR(gAIScoreList.scores, 85);
    gAIScoreList.scores = (combat_aiscore*)HALLOC(max * sizeof(combat_aiscore), 89);
    N64memset(gAIScoreList.scores, 0, max * sizeof(combat_aiscore));
    gAIScoreList.max = max;
    gAIScoreList.count = 0;
}

// Add an entry (if there is room): a cell (x, y), a spell slot (1-based, 0 = none),
// its score and the fighter it is about.
void CombatAIScore::SetEntry(u8 x, u8 y, u8 spellSlot, u8 score, CombatEntity* ent) {
    if (gAIScoreList.count < gAIScoreList.max) {
        gAIScoreList.scores[gAIScoreList.count].spell_pri = score;
        gAIScoreList.scores[gAIScoreList.count].x = x;
        gAIScoreList.scores[gAIScoreList.count].y = y;
        gAIScoreList.scores[gAIScoreList.count].spellSlot = spellSlot;
        gAIScoreList.scores[gAIScoreList.count].combatEnt = ent;
        gAIScoreList.count++;
    }
}

// Sort the list, best first (or worst first if `lowestFirst`).
void CombatAIScore::Sort(bool lowestFirst) {
    if (gAIScoreList.count > 1)
        Quicksort::Sort((void**)gAIScoreList.scores, gAIScoreList.count, sizeof(combat_aiscore),
                        lowestFirst ? (Sorter)SortFuncB : (Sorter)SortFuncA);
}

// Keep only the entries with the same score as the first one.
void CombatAIScore::MoveEntry() {
    u16 count = gAIScoreList.count;
    u8 best = gAIScoreList.scores[0].spell_pri;
    for (u16 i = 1; i < count; i++) {
        if (gAIScoreList.scores[i].spell_pri != best) {
            gAIScoreList.count = i;
            break;
        }
    }
}

// Free the list.
void CombatAIScore::Free() {
    FREEPTR(gAIScoreList.scores, 215);
}
