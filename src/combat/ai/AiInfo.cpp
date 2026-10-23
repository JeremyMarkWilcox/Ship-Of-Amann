// =============================================================================
// Combat AI: setting up an enemy's AI info
//
// Each computer-controlled fighter gets a CombatAIInfo: its spare weapon,
// morale, the spells it can cast (known spells and those in its armor,
// shield and weapon), and a fighting style ("command") chosen from its
// weapon, its spells and its Intelligence.
//
// Used by: combat entities (CombatEntity::Init / FreeAi), the combat AI.
//
// ROM: 0x5C570-0x5C910 (Rev 1); yaml name "unk_5c570" (debug yaml: combat/aiInfo)
// =============================================================================
// BUILD: unk_5c570 5c570

#include "globals.h"
#include "combat/CombatEntity.h"

// Is entity `index` one of the bosses?
bool CombatAI::IsBoss(u8 index) {
    switch (index) {
        case EntInd_NightBoss3:
        case EntInd_NightBoss2:
        case EntInd_NightBoss1:
        case EntInd_BanditBoss3:
        case EntInd_BanditBoss2:
        case EntInd_BanditBoss:
        case EntInd_ChaosMjr:
        case EntInd_Kitarak:
        case EntInd_LizardManBoss:
        case EntInd_Pochanargat:
        case EntInd_Ehud:
        case EntInd_Lugash:
        case EntInd_Wight:
            return true;
    }
    return false;
}

// Fill in the AI info for fighter `ent`, entity `id`.
void CombatAI::Init(CombatAIInfo* info, ItemID id, CombatEntity* ent) {
    u8 index = GETINDEX(id);
    EntityRAM* entity = &gEntityDB->entities[index];
    info->waitTurns = 0;
    info->weapon = NULL;
    // a spare weapon, for entities with a third weapon in the database
    // (read as s16 here: "none" is -1)
    if ((s16)entity->weapon[2] != -1 && (s16)entity->weapon[0] != -1) {
        ALLOC(info->weapon, 99);
        createTempWeapon(info->weapon, entity->weapon[0]);
    }
    bool hasSpell = false;
    u8 i = 0;
    info->entIndex = -1;
    info->morale = entity->morale;
    CharSheet* chara = ent->charSheetP;
    // known spells
    SpellBook* book = chara->spellbook;
    for (; i < 5; i++) {
        if (book->spells[i] != NULL) {
            info->spells[i] = GETINDEX(book->spells[i]->base.id);
            hasSpell = true;
        }
        else info->spells[i] = SpellInd_NONE;
    }
    // spells in the armor and the shield
    if (chara->armor[0] != NULL && chara->armor[0]->base.spellCharge != NULL) {
        info->spells[i] = GETINDEX(chara->armor[0]->base.spellCharge->Spell->base.id);
        hasSpell = true;
    }
    else info->spells[i] = SpellInd_NONE;
    i++;
    if (chara->armor[1] != NULL && chara->armor[1]->base.spellCharge != NULL) {
        info->spells[i] = GETINDEX(chara->armor[1]->base.spellCharge->Spell->base.id);
        hasSpell = true;
    }
    else info->spells[i] = SpellInd_NONE;
    i++;
    // written this way to match the original (last resort, no code): two more uses of book rank it
    // above hasSpell when registers are handed out
    asm volatile ("" : : "r"(book), "r"(book));
    WeaponInstance* weapon = chara->weapons;
    bool smart = CharStats::getBase(chara->Stats, STAT_INT) >= 15;
    if (weapon == NULL) {
        info->command = 5;
        info->spells[i] = SpellInd_NONE;
        info->attackMode = 2;
    }
    else {
        // the weapon's spell
        if (weapon->base.spellCharge != NULL) {
            info->spells[i] = GETINDEX(weapon->base.spellCharge->Spell->base.id);
            hasSpell = true;
        }
        else info->spells[i] = SpellInd_NONE;
        if (weapon->range != 0) {
            if (hasSpell) {
                if (IsBoss(index)) info->command = 10;
                else if (isBreathSpitOrSpikes(weapon)) info->command = 8;
                else info->command = 7;
                info->attackMode = 2;
            }
            else {
                // written this way to match the original: each branch sets both fields
                // (the scheduler then loads the 1 before the command store, as in the ROM)
                if (isBreathSpitOrSpikes(weapon)) {
                    info->command = 4;
                    info->attackMode = 1;
                }
                else if (!smart) {
                    info->command = 2;
                    info->attackMode = 1;
                }
                else {
                    info->command = 3;
                    info->attackMode = 1;
                }
            }
        }
        else if (hasSpell) {
            if (IsBoss(index)) info->command = 9;
            else info->command = 6;
            info->attackMode = 2;
        }
        else {
            if (smart) info->command = 1;
            else info->command = 0;
            info->attackMode = 0;
        }
    }
    // written this way to match the original (last resort, no code): keeps weapon live to here, so
    // it ranks below info->spells when registers are handed out
    asm volatile ("" : : "r"(weapon), "r"(weapon), "r"(weapon), "r"(weapon));
    info->combatEnt = ent;
    info->flags = AIFlag_08;
    info->pathPos = -1;
    info->pathEnd = 0;
    info->wantedMode = info->attackMode;
}

// Free the AI info's spare weapon.
void CombatAI::Free(CombatAIInfo* info) {
    if (info->weapon) {
        passto_clear_weapon_effects(info->weapon);
        FREE(info->weapon, 318);
    }
}
