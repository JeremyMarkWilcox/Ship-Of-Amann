// =============================================================================
// Combat: the Shadow merge
//
// When Alaron merges with his Shadow after the fight, he gets stat points,
// the Shadow's better skills and its spells.
//
// Used by: the end of the Shadow battle.
//
// ROM: 0x680F0-0x68390 (Rev 1); yaml name "combat/shadowMerge"
// =============================================================================
// BUILD: combat/shadowMerge 680f0

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "game/eventFlag.h"

// Alaron takes in his Shadow (combat entity `shadowIndex`): more stats and
// protection, the Shadow's skill and weapon levels where they are higher
// (at least +2 each), and its spells.
void ShadowMergeBoost(s8 shadowIndex) {
    CharSheet* alaron = PARTY->Members[0];
    CombatEntity** ents = gCombatP->combatEnts;
    CharSheet* shadow = ents[shadowIndex]->charSheetP;
    CharStats_s* stats = alaron->Stats;
    CharStats::AddBase(stats, STAT_STR, 6);
    CharStats::AddBase(stats, STAT_INT, 3);
    CharStats::AddBase(stats, STAT_WIL, 3);
    CharStats::AddBase(stats, STAT_END, 3);
    CharStats::AddBase(stats, STAT_STAM, 10);
    alaron->EXP->protection += 5;
    CharSkills* mySkills = alaron->Skills;
    CharSkills* shadowSkills = shadow->Skills;
    u8 i;
    s8 gain;
    for (i = 0; i < SKILLCOUNT; i++) {
        if (shadowSkills->getModdedSkill(i)) {
            gain = shadowSkills->capSkillBaseMax(i) - mySkills->capSkillBaseMax(i);
            if (gain < 1) gain = 2;
            mySkills->AddToBaseSkill(i, gain);
        }
    }
    for (i = 0; i < WEAPONCOUNT; i++) {
        if (shadowSkills->getModdedWeapon(i)) {
            gain = shadowSkills->capWeaponBaseMax(i) - mySkills->capWeaponBaseMax(i);
            if (gain < 1) gain = 2;
            mySkills->AddToBaseWeapon(i, gain);
        }
    }
    // PORT (U4, sweep S-07): when the Shadow HAS a shield skill, as for the skills and weapons above; the ROM's test
    // was inverted (`!`), and the Shadow has Shield 8: Alaron never got the gain
    if (shadowSkills->getModdedSheild()) {
        gain = shadowSkills->capSheildBaseMax() - mySkills->capSheildBaseMax();
        if (gain < 1) gain = 2;
        mySkills->AddToBaseShield(gain);
    }
    SpellBook* shadowBook = shadow->spellbook;
    SpellBook* myBook = alaron->spellbook;
    for (i = 0; i < shadowBook->count; i++) {
        SpellInstance* spell = shadowBook->spells[i];
        if (spell != NULL) {
            u8 index;
            if (myBook->HaveSpell(spell->base.id, &index)) {
                // known already: raise its level (at least +2, at most 10)
                SpellInstance* mine = myBook->spells[index];
                gain = spell->level - mine->level;
                if (gain < 1) gain = 2;
                s16 level = mine->level + gain;
                if (level > 10) level = 10;
                mine->level = level;
            }
            else myBook->NewSpell(spell->base.id, spell->level);
        }
    }
    setEventFlag(FLAG_ShadowMerge, true);
}
