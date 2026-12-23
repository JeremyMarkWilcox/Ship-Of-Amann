// =============================================================================
// Save: party members in a save file
//
// Writes a party member (and Alaron's name and extra spells) into a save file
// and reads it back: experience, stats, skills, equipment, spell book, spell
// and potion effects. Everything goes through the bit stream of SaveFile.cpp
// with as few bits as each value needs (see the SaveBits_ sizes in
// savefiles.h). An empty slot is skipped by advancing the stream the same
// number of bits, so every record always has the same size.
// (The original file name was ./src/saveParty.cpp.)
//
// Used by: the save and load game code (game state files, Controller Pak).
//
// ROM: 0x19130-0x1A310 (Rev 1); yaml name "saveParty"
// BUILD: saveParty 19130
//
// All 32 functions match in C++.
// =============================================================================

#define FILENAME "./src/saveParty.cpp"

#include "globals.h"
#include "save/savefiles.h"
#include "gameclasses/entity.h"
#include "gameclasses/party.h"
#include "gameclasses/spells.h"
#include "world/world.h"

// Save a potion effect (or skip its bits if there is none).
void SaveParty::SavePotionEffect(SaveFile* sav, PotionEffect* pot) {
    if (!pot) Advance(sav, SaveBits_PotionTimer);
    else {
        SaveBits(sav, pot->ID, SaveBits_PotionID);
        SaveBits(sav, pot->power, SaveBits_PotionPower);
        SaveTimer(sav, pot->timer);
    }
}

// Load a potion effect and put it on `chara`.
u8 SaveParty::LoadPotionEffect(SaveFile* sav, CharSheet* chara) {
    u8 id = LoadBits(sav, SaveBits_PotionID);
    // U13: read in the save's order (the arguments' order is unspecified in C++: g++ read the timer first)
    u8 power = LoadBits(sav, SaveBits_PotionPower);
    s32 timer = LoadTimer(sav);
    if (!id) {
        // PORT FIX: the Stealth potion is number 16, which four bits save as 0, an empty slot: a load ended it. Its time is
        // in the save, though (an empty slot's is 0).
        if (!timer) return 0;
        id = POTION_STEALTH;
    }
    Entity::ApplyPotionEffect(chara, id, power, timer);
    return 0;
}

// Save a spell effect (or skip its bits if there is none).
void SaveParty::SaveSpellEffect(SaveFile* sav, Temp_enchant* ench) {
    if (!ench) Advance(sav, SaveBits_SpellEffect);
    else {
        SaveBits(sav, ench->lv, SaveBits_SpellLV);
        SaveBits(sav, ench->index, SaveBits_SpellIndex);
        SaveBits(sav, ench->varA & 0x1F, SaveBits_SpellVarA);
        SaveBits(sav, ench->varB != 0, SaveBits_SpellVarB);
        SaveTimer(sav, ench->timer);
    }
}

// Load a spell effect (NULL if the slot is empty).
Temp_enchant* SaveParty::LoadSpellEffect(SaveFile* sav) {
    u8 level = LoadBits(sav, SaveBits_SpellLV);
    if (!level) {
        Advance(sav, SaveBits_SpellSkip);
        return NULL;
    }
    Temp_enchant* ench;
    ALLOC(ench, 167);
    // U13: read in the save's order (the arguments' order is unspecified in C++: g++ read varB first)
    u8 index = LoadBits(sav, SaveBits_SpellIndex);
    u8 varA = LoadBits(sav, SaveBits_SpellVarA);
    bool varB = (u8)LoadBits(sav, SaveBits_SpellVarB) != 0;
    TempEnchant::Init(ench, index, level, 0, varA, varB);
    if (ench->varA == 0x1F) ench->varA = -1;   // 5 bits: 0x1F stands for -1
    ench->timer = LoadTimer(sav);
    return ench;
}

// Save a stat change: the stat in the top bits, the amount + 50 in the low 7.
void SaveParty::SaveStatMod(SaveFile* sav, StatMod* mod) {
    if (!mod) Advance(sav, SaveBits_StatMod);
    else {
        u16 amount = (mod->mod + 50) & 0x7F;   // in its own local (found by the permuter)
        SaveBits(sav, amount | mod->stat << 7, SaveBits_StatMod);
    }
}

// Load a stat change (NULL if there is none).
StatMod* SaveParty::LoadStatMod(SaveFile* sav) {
    u16 bits = LoadBits(sav, SaveBits_StatMod);
    if (!bits) return NULL;
    StatMod* mod;
    ALLOC(mod, 225);
    SetStatMod(mod, bits >> 7, (bits & 0x7F) - 50);
    return mod;
}

// Save an item: its ID, spell charges and stat change.
void SaveParty::SaveItem(SaveFile* sav, ItemInstance* item) {
    if (!item) Advance(sav, SaveBits_ItemInstance);
    else if (!item->id) Advance(sav, SaveBits_ItemInstance);
    else {
        SaveBits(sav, item->id, SaveBits_ItemID);
        u32 charges = 0;
        if (item->spellCharge) charges = item->spellCharge->Charges;
        SaveBits(sav, charges, SaveBits_SpellCharge);
        SaveStatMod(sav, item->statMod);
    }
}

// Load an item into `item`.
void SaveParty::LoadItem(SaveFile* sav, ItemInstance* item) {
    if (!item) Advance(sav, SaveBits_ItemInstance);
    else {
        u16 value = LoadBits(sav, SaveBits_ItemID);
        if (!value) Advance(sav, SaveBits_SpellCharge + SaveBits_StatMod);
        else {
            item->InitItem(value);
            u8 charges = LoadBits(sav, SaveBits_SpellCharge);
            if (item->spellCharge) item->spellCharge->Charges = charges;
            if (item->statMod) HFREE(item->statMod, 308);
            item->statMod = LoadStatMod(sav);
        }
    }
}

// Save the experience points.
void SaveParty::SaveCharEXP(SaveFile* sav, CharExp* exp) {
    if (!exp) Advance(sav, SaveBits_CharExp);
    else {
        SaveBits(sav, exp->total, SaveBits_Experience);
        SaveBits(sav, exp->spending, SaveBits_Experience);
    }
}

// Load the experience points.
void SaveParty::LoadCharEXP(SaveFile* sav, CharExp* exp) {
    if (!exp) Advance(sav, SaveBits_CharExp);
    else {
        exp->total = LoadBits(sav, SaveBits_Experience) & 0xFFFFFF;
        exp->spending = LoadBits(sav, SaveBits_Experience) & 0xFFFFFF;
    }
}

// Save the stats.
void SaveParty::SaveCharStats(SaveFile* sav, CharSheet* chara) {
    if (!chara->Stats) Advance(sav, SaveBits_CharStats);
    else CharStats::Save(chara->Stats, sav);
}

// Load the stats.
void SaveParty::LoadCharStats(SaveFile* sav, CharStats_s* stats) {
    if (!stats) Advance(sav, SaveBits_CharStats);
    else CharStats::Load(stats, sav);
}

// Save the level of every spell of `school` (0 for spells not known).
void SaveParty::SaveSpell(SaveFile* sav, SpellBook* book, u8 school) {
    u8 slot;
    if (school == SCHOOL_Chaos) school = SCHOOL_Star;
    u8 first = gSpellDBp->schools2[school];
    u8 end = first + gSpellDBp->Schools[school];
    for (u8 i = first; i < end; i++) {
        if (book->HaveSpell(gSpellDBp->spells[i].Id, &slot)) SaveBits(sav, book->spells[slot]->level, SaveBits_SpellLV);
        else Advance(sav, SaveBits_SpellLV);
    }
}

// Load the spells of `school` into the spell book.
void SaveParty::LoadSpell(SaveFile* sav, SpellBook* book, u8 school) {
    if (school == SCHOOL_Chaos) school = SCHOOL_Star;
    u8 first = gSpellDBp->schools2[school];
    u8 end = first + gSpellDBp->Schools[school];
    for (u8 i = first; i < end; i++) {
        u16 level = LoadBits(sav, SaveBits_SpellLV);
        if (level) book->NewSpell(gSpellDBp->spells[i].Id, level);
    }
}

// Save the spells everyone can learn and those of the character's school.
void SaveParty::SaveSpellsFromSchool(SaveFile* sav, SpellBook* book, u8 school) {
    if (!book) Advance(sav, SaveBits_SpellSchools);
    else {
        SaveSpell(sav, book, SCHOOL_NONE);
        SaveSpell(sav, book, school);
        u8 unused = Save_SchoolMax - gSpellDBp->Schools[school];
        if (unused) Advance(sav, (u8)(unused * SaveBits_SpellLV));
    }
}

// Load the spells everyone can learn and those of the character's school.
void SaveParty::LoadSpellsFromSchool(SaveFile* sav, SpellBook* book, u8 school) {
    if (!book) Advance(sav, SaveBits_SpellSchools);
    else {
        LoadSpell(sav, book, SCHOOL_NONE);
        LoadSpell(sav, book, school);
        u8 unused = Save_SchoolMax - gSpellDBp->Schools[school];
        if (unused) Advance(sav, (u8)(unused * SaveBits_SpellLV));
    }
}

// Save the in-game clock.
void SaveParty::SaveInGameTime(SaveFile* sav) {
    SaveBits(sav, World::GetTime(TerrainPointer), SaveBits_Word);
}

// Load the in-game clock.
void SaveParty::LoadInGameTime(SaveFile* sav) {
    World::SetTime(TerrainPointer, LoadBits(sav, SaveBits_Word));
}

// Save the party's gold.
void SaveParty::SaveGold(SaveFile* sav) {
    SaveBits(sav, PARTY->Gold, SaveBits_Word);
}

// Load the party's gold.
u32 SaveParty::LoadGold(SaveFile* sav) {
    return LoadBits(sav, SaveBits_Word);
}

// Save a timer, in units of 2 in-game minutes.
void SaveParty::SaveTimer(SaveFile* sav, u32 t) {
    // U13: "forever" (-1) as 0xFFF, the value LoadTimer reads back as -1 (the ROM wrote 2603: 87 hours)
    u32 v = t == (u32)-1 ? 0xFFF : t / MINUTES(2);
    if (v > 0xFFF) v = 0xFFE;
    SaveBits(sav, (u16)v, SaveBits_Timer);
}

// Load a timer (-1 for "forever").
s32 SaveParty::LoadTimer(SaveFile* sav) {
    u32 value = LoadBits(sav, SaveBits_Timer);
    if (value == 0xFFF) value = -1;
    else value *= MINUTES(2);
    return value;
}

// Save Alaron's name and his spells of the three schools he can mix.
void SaveParty::SaveAlaron(SaveFile* sav, CharSheet* alaron) {
    u8 length = strlen(alaron->name);
    for (u8 i = 0; i < length; i++) SaveBits(sav, alaron->name[i], SaveBits_Byte);
    Advance(sav, (20 - length) * SaveBits_Byte);
    SaveSpell(sav, alaron->spellbook, SCHOOL_Elemental);
    SaveSpell(sav, alaron->spellbook, SCHOOL_Naming);
    SaveSpell(sav, alaron->spellbook, SCHOOL_Necromancy);
}

// Load Alaron's name and spells.
void SaveParty::LoadAlaron(SaveFile* sav, CharSheet* alaron) {
    N64memset(alaron->name, 0, 20);
    for (u8 i = 0; i < 20; i++) alaron->name[i] = LoadBits(sav, SaveBits_Byte);
    LoadSpell(sav, alaron->spellbook, SCHOOL_Elemental);
    LoadSpell(sav, alaron->spellbook, SCHOOL_Naming);
    LoadSpell(sav, alaron->spellbook, SCHOOL_Necromancy);
}

// Save a party member (without spell and potion effects).
void SaveParty::SaveCharSheet(SaveFile* sav, CharSheet* chara) {
    u8 i;
    if (!chara) Advance(sav, SaveBits_CharSheet);
    else {
        SaveBits(sav, (u8)chara->ID, SaveBits_Byte);   // the entity index
        SaveCharEXP(sav, chara->EXP);
        SaveCharStats(sav, chara);
        chara->Skills->Save(sav);
        for (i = 0; i < 2; i++) SaveItem(sav, &chara->armor[i]->base);   // armor, shield
        SaveItem(sav, &chara->weapons->base);
        for (i = 0; i < GEARTOTAL; i++) SaveItem(sav, &chara->pItemList->pItem[i]->base);
        SaveSpellsFromSchool(sav, chara->spellbook, chara->EXP->school);
    }
}

// Load a party member (NULL if the slot is empty).
CharSheet* SaveParty::LoadCharSheet(SaveFile* sav) {
    CharSheet* chara;
    u8 i;
    u16 id = LoadBits(sav, SaveBits_Byte);
    if (!id) {
        Advance(sav, SaveBits_CharSheet - SaveBits_Byte);
        return NULL;
    } else {
        ALLOC(chara, 952);
        Entity::Init(chara, (ItemID)(id + (DB_ENTITY << 8)), 3);
        Entity::UnequipAll(chara);
        LoadCharEXP(sav, chara->EXP);
        LoadCharStats(sav, chara->Stats);
        chara->Skills->LoadAll(sav);
        LoadArmor(sav, chara);
        LoadShield(sav, chara);
        LoadWeapon(sav, chara);
        for (i = 0; i < GEARTOTAL; i++) LoadGear(sav, chara);
        chara->spellbook->Clear();
        chara->spellbook->Reset(0);
        LoadSpellsFromSchool(sav, chara->spellbook, chara->EXP->school);
    }
    return chara;
}

// Save a party member with its spell and potion effects.
void SaveParty::SaveCharSheetEffects(SaveFile* sav, CharSheet* chara) {
    u8 i;
    if (!chara) Advance(sav, SaveBits_SpellEffects + SaveBits_PotionEffects + SaveBits_CharSheet);
    else {
        SaveCharSheet(sav, chara);
        if (chara->effects) {
            for (i = 0; i < MAGIC_FXMAX; i++) SaveSpellEffect(sav, chara->effects[i]);
        } else Advance(sav, SaveBits_SpellEffects);
        if (chara->potionEffects) {
            for (i = 0; i < POTION_FXMAX; i++) SavePotionEffect(sav, chara->potionEffects[i]);
        } else Advance(sav, SaveBits_PotionEffects);
    }
}

// PORT (U29, SV-02): see savefiles.h. The same bits as SaveCharSheetEffects.
void Port_SaveSheetEffects(SaveFile* sav, CharSheet* sheet, CharSheet* live) {
    if (!sheet) {
        SaveParty::SaveCharSheetEffects(sav, sheet);
        return;
    }
    if (!live || live->ID != sheet->ID) live = sheet;   // (never: BenchParty copies Members[i] into slot i)
    SaveParty::SaveCharSheet(sav, sheet);
    if (live->effects) {
        for (u8 i = 0; i < MAGIC_FXMAX; i++) {
            Temp_enchant* e = live->effects[i];
            SaveParty::SaveSpellEffect(sav, e && e->timer != (u32)-1 ? e : NULL);
        }
    } else SaveParty::Advance(sav, SaveBits_SpellEffects);
    if (live->potionEffects) {
        for (u8 i = 0; i < POTION_FXMAX; i++) SaveParty::SavePotionEffect(sav, live->potionEffects[i]);
    } else SaveParty::Advance(sav, SaveBits_PotionEffects);
}

// Load a party member with its spell and potion effects.
CharSheet* SaveParty::LoadCharSheetEffects(SaveFile* sav) {
    u8 i;
    CharSheet* chara = LoadCharSheet(sav);
    if (!chara) {
        Advance(sav, SaveBits_SpellEffects + SaveBits_PotionEffects);
        return NULL;
    } else {
        Port_LoadSheetEffects(sav, chara);
        chara->portrait = loadBorg8(gEntityDB->GetPortrait(chara->ID));
    }
    return chara;
}

// The spell and potion effects of a loaded sheet (LoadCharSheetEffects; apart so the data check can run it without
// the portrait).
void Port_LoadSheetEffects(SaveFile* sav, CharSheet* chara) {
    for (u8 i = 0; i < MAGIC_FXMAX; i++) {
        Temp_enchant* ench = SaveParty::LoadSpellEffect(sav);
        // PORT (U13, sweep 3 B-03): a slot the loaded gear already filled keeps the gear's own effect (the ROM
        // overwrote it: the gear's copy leaked and RemoveEquipment no longer found its "forever" timer)
        if (ench && chara->effects[i]) { FREE(ench, 3125); }
        else if (ench) chara->effects[i] = ench;
    }
    ALLOCS(chara->potionEffects, sizeof(PotionEffect*) * POTION_FXMAX, 1855);
    N64memset(chara->potionEffects, 0, sizeof(PotionEffect*) * POTION_FXMAX);
    for (u8 i = 0; i < POTION_FXMAX; i++) SaveParty::LoadPotionEffect(sav, chara);
}

// Load and equip the shield.
void SaveParty::LoadShield(SaveFile* sav, CharSheet* chara) {
    if (chara->armor[1]) Entity::RemoveShield(chara);
    u16 id = LoadBits(sav, SaveBits_ItemID);
    if (!id) Advance(sav, SaveBits_ItemInstance - SaveBits_ItemID);
    else {
        u8 charges = LoadBits(sav, SaveBits_SpellCharge);
        StatMod* mod = LoadStatMod(sav);
        // PORT FIX: what he wore when the game was saved he wears when it is loaded, even if he could no longer put it on
        // (his skill lowered in the F2 panel, say): the original went on with a shield he then didn't have, and crashed
        if (Entity::EquipSheild(chara, (s16)id, mod)) Entity::EquipArmorOrShield(chara, id, mod, true);
        if (chara->armor[1]->base.spellCharge) chara->armor[1]->base.spellCharge->Charges = charges;
    }
}

// Load and equip the weapon.
void SaveParty::LoadWeapon(SaveFile* sav, CharSheet* chara) {
    if (chara->weapons) Entity::UnequipWeapons(chara);
    ItemID id = LoadBits(sav, SaveBits_ItemID);
    if (!id) Advance(sav, SaveBits_ItemInstance - SaveBits_ItemID);
    else {
        u8 charges = LoadBits(sav, SaveBits_SpellCharge);
        StatMod* mod = LoadStatMod(sav);
        if (Entity::EquipWeapon(chara, id, mod)) {   // PORT FIX: the same (his strength lowered: EquipWeapon's own lines, unasked)
            ALLOC(chara->weapons, 887);
            createTempWeapon(chara->weapons, id);
            Entity::ApplyEquipment(chara, chara->weapons, mod, 0);
        }
        if (chara->weapons->base.spellCharge) chara->weapons->base.spellCharge->Charges = charges;
    }
}

// Load and equip the body armor.
void SaveParty::LoadArmor(SaveFile* sav, CharSheet* chara) {
    if (chara->armor[0]) Entity::RemoveArmor(chara);
    u16 id = LoadBits(sav, SaveBits_ItemID);
    if (!id) Advance(sav, SaveBits_ItemInstance - SaveBits_ItemID);
    else {
        u8 charges = LoadBits(sav, SaveBits_SpellCharge);
        Entity::EquipArmor(chara, id, LoadStatMod(sav));
        if (chara->armor[0]->base.spellCharge) chara->armor[0]->base.spellCharge->Charges = charges;
    }
}

// Load one piece of other gear and put it on.
void SaveParty::LoadGear(SaveFile* sav, CharSheet* chara) {
    u16 id = LoadBits(sav, SaveBits_ItemID);
    if (!id) Advance(sav, SaveBits_ItemInstance - SaveBits_ItemID);
    else {
        u8 charges = LoadBits(sav, SaveBits_SpellCharge);
        // PORT (K10, B17/E04): the ROM took EquipGear's result (0 on success) as the slot, so every piece's charges
        // landed on gear slot 0: a wand there took the next piece's (0 for gear without a spell: the "dummy wand"),
        // and a wand in a later slot came back full after every load. The slot is the free one EquipGear fills.
        s32 slot = chara->pItemList->FindFreeSlot();
        u32 error = Entity::EquipGear(chara, id, LoadStatMod(sav));
        if (!error && slot >= 0 && chara->pItemList->pItem[slot] && chara->pItemList->pItem[slot]->base.spellCharge)
            chara->pItemList->pItem[slot]->base.spellCharge->Charges = charges;
    }
}
