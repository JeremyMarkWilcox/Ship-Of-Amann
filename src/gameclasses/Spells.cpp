// =============================================================================
// Game classes: spells
//
// A learned spell (SpellInstance) is filled in from the spell database
// (gSpellDBp). This file also has:
//   - prices for training a spell (experience and gold) and its ingredient
//   - which spells can be cast in battle
//   - temporary enchantments (Temp_enchant): a spell effect with a timer
//   - spell charges on items, and a character's spell book (SpellBook)
//
// Used by: characters (entity), items, combat, the trainer and shop menus.
//
// ROM: 0x7B440-0x7BB40 (Rev 1; splat name spells)
// BUILD: spells 7b440
// =============================================================================
// Not built into the ROM yet: 15 of 16 functions match (TempSpell::Init differs
// only in register choice).

#include "include_rom.h"
#include "globals.h"
#include "gameclasses/spells.h"
#include "combat/Visuals.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "world/world.h"

#define FILENAME "../gameclasses/spell.cpp"
#define MAX_SPELLBOOK 128   // room in NewSpell's list (the ROM's stack array: 0x200 bytes)

// Fill in spell <id> at rank <rank> from the spell database.
void TempSpell::Init(SpellInstance *spell, ItemID id, u8 rank) {
    u8 index = GETINDEX(id);
    spell->level = rank;
    spell->base.id = id;
    SpellRAM *data = &gSpellDBp->spells[index];
    spell->base.name = data->name;
    spell->school = data->school;
    spell->damage = data->damage;
    spell->stamina = data->stamina;
    spell->cast = data->CastedMagic;
    spell->target = data->target;
    spell->wizard = data->wizard;
    spell->special = data->Aspect;
    spell->range = data->range;
    spell->cost = data->ingredient;
    spell->expMod = data->expMod * 50;
    spell->aspect_flag = data->aspectFlag;
    spell->base.statMod = NULL;
    spell->base.spellCharge = NULL;
}

// Experience needed to train the spell to the next rank.
s32 TempSpell::GetExpPrice(SpellInstance *spell) {
    s32 next = spell->level + 1;
    return next * next * spell->expMod;
}

// Gold needed to train the spell to the next rank.
s32 TempSpell::GetGoldPrice(SpellInstance *spell) {
    if (spell->level) return (spell->level + 1) * 40;
    return 200;
}

// The item used up when casting the spell.
ItemID TempSpell::GetIngredient(SpellInstance *spell) {
    switch (spell->cost) {
    case SPELLUSE_Spice: return itemID_array[ItemInd_Spice];
    case SPELLUSE_Herb: return itemID_array[ItemInd_Herb];
    case SPELLUSE_Gemstone: return itemID_array[ItemInd_Gemstone];
    }
    return itemID_array[ItemInd_Spice];
}

// Can the spell be cast in battle?
u8 TempSpell::IsBattleSpell(SpellInstance *spell) {
    switch (GETINDEX(spell->base.id)) {
    case SpellInd_Immolation:
    case SpellInd_Escape:
    case SpellInd_AirShield:
    case SpellInd_ControlElem:
    case SpellInd_debilitation:
    case SpellInd_Strength:
    case SpellInd_Teleportation:
    case SpellInd_Brilliance:
    case SpellInd_Stupidity:
    case SpellInd_Charming:
    case SpellInd_ControlMarquis:
    case SpellInd_Endurance:
    case SpellInd_Weakness:
    case SpellInd_CheatDeath:
    case SpellInd_AcidBolt:
    case SpellInd_AuraOfDeath:
    case SpellInd_WraithTouch:
    case SpellInd_ControlZombies:
    case SpellInd_Darkness:
    case SpellInd_Haste:
    case SpellInd_Exhaustion:
    case SpellInd_Stamina:
    case SpellInd_tapStamina:
    case SpellInd_WallOfBones:
    case SpellInd_SpiritShield:
    case SpellInd_Poison:
    case SpellInd_Mirror:
    case SpellInd_VsElemental:
    case SpellInd_VsNaming:
    case SpellInd_VsNecromancy:
    case SpellInd_VsStar:
    case SpellInd_Photosynthesis:
    case SpellInd_SolarWrath:
    case SpellInd_StarlightShield:
    case SpellInd_Dexterity:
    case SpellInd_Clumsiness:
    case SpellInd_FrozenDoom:
    case SpellInd_Light:
    case SpellInd_StellarGravity:
    case SpellInd_WebOfStarlight:
        return true;
    }
    return false;
}

// Always true (it looks the spell up but ignores the result).
u8 TempSpell::Ret1(SpellInstance *spell) {
    GETINDEX(spell->base.id);
    return true;
}

// Is the spell at the highest rank (10)?
u8 TempSpell::IsMaxRank(SpellInstance *spell) { return spell->level > 9; }

// Fill in a temporary enchantment: spell <index> at level <level>, lasting <timer>.
void TempEnchant::Init(Temp_enchant *ench, u8 index, u8 level, u32 timer, u8 varA, u32 varB) {
    ench->index = index;
    ench->lv = level;
    ench->timer = timer;
    ench->varA = varA;
    ench->school = gSpellDBp->spells[index].school;
    ench->varB = varB;
    ench->SpellVisualIndex = 0xFFFF;
    ench->unkc = 0;    // PORT (U5): no applied amount kept (the ROM left these two unused and unset)
    ench->unk10 = 0;
}

// Stop the enchantment's visual effect (only in combat, if it has one).
void TempEnchant::StopSpellVisual(Temp_enchant *ench) {
    if (ench->SpellVisualIndex != 0xFFFF && gGlobals.gameStateA == GameStateA_Combat)
        EndCastVisuals(ench->SpellVisualIndex);
}

// Count the enchantment's timer down. Returns true once it has run out.
//   daySpeed 0 (time stopped) still counts down 10 seconds per call.
//   A timer of 0xFFFFFFFF never runs out.
u8 TempEnchant::IncTimer(Temp_enchant *ench, u16 daySpeed, int delta) {
    u32 timer = ench->timer;
    if (timer < 0xFFFFFFFF) {
        if (timer == 0) return true;
        if (daySpeed != 0) {
            u32 passed = daySpeed * delta;
            if (passed < timer) ench->timer -= passed;
            else ench->timer = 0;
        }
        else {
            if (timer > SECONDS(10)) ench->timer -= SECONDS(10);
            else ench->timer = 0;
        }
    }
    return false;
}

// Put <charges> charges of spell number <spellIndex> (in SpellList) on an item.
void malloc_equip_spell(SpellCharges *charges, u8 spellIndex, u8 count, u8 rank) {
    SpellInstance *spell;
    ALLOC(spell, 312);
    charges->Spell = spell;
    TempSpell::Init(spell, IDSpell(SpellList[spellIndex]), rank);
    charges->Charges = count;
}

// Unused: free the spell of a SpellCharges.
void FreeChargeSpell(SpellInstance **spell) {
    if (*spell) {
        (*spell)->base.RemoveStatSpell();
        FREE(*spell, 328);
    }
}

// Make an empty spell book with room for <entries> spells.
void SpellBook::Reset(u8 entries) {
    count = 0;
    spells = NULL;
    if (entries) {
        spells = (SpellInstance **)HALLOC(entries * sizeof(SpellInstance *), 346);
        N64memset(spells, 0, entries * sizeof(SpellInstance *));
    }
}

// Learn spell <id> at rank <rank>: the book is rebuilt one entry bigger.
void SpellBook::NewSpell(ItemID id, u8 rank) {
    u16 saved[MAX_SPELLBOOK][2];   // id and rank of each spell already known
    u8 i;
    if (count) {
        for (i = 0; i < count; i++) {
            saved[i][0] = spells[i]->base.id;
            saved[i][1] = spells[i]->level;
        }
    }
    i = count + 1;   // i holds the new count for a moment (as in the original)
    Clear();
    Reset(i);
    count = i;

    for (i = 0; i < count - 1; i++) {
        SpellInstance *spell;
        ALLOC(spell, 409);
        spells[i] = spell;
        TempSpell::Init(spell, (ItemID)saved[i][0], saved[i][1]);
    }
    SpellInstance *spell;
    ALLOC(spell, 413);
    spells[i] = spell;
    TempSpell::Init(spell, id, rank);
}

// Does the book have spell <id>? If so, its place goes in *index.
u8 SpellBook::HaveSpell(ItemID id, u8 *index) {
    if (spells == NULL) return false;
    for (u8 i = 0; i < count; i++) {
        SpellInstance *spell = spells[i];
        if (spell && spell->base.id == id) {
            *index = i;
            return true;
        }
    }
    return false;
}

// Free all spells and the book's list.
void SpellBook::Clear() {
    if (spells) {
        for (u32 i = 0; i < count; i++) {
            if (spells[i]) {
                spells[i]->base.RemoveStatSpell();
                FREE(spells[i], 493);
            }
        }
        FREE(spells, 497);
    }
}
