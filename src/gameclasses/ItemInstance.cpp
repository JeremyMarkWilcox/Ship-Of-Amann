// =============================================================================
// Game classes: item instances (ItemInstance)
//
// An ItemInstance is the part every owned item has: its ID, name, aspect,
// price, and an optional stat change and spell with charges. InitItem() fills
// one in from the right database (armor, weapon, potion or other gear), and
// GetPrice() looks the price up again.
// (The original file name was ../gameclasses/generic.cpp.)
//
// Used by: weapon, armor and gear instances, inventories, shops.
//
// ROM: 0x73390-0x738E0 (Rev 1); yaml name "gameclasses/itemInstance"
// BUILD: gameclasses/itemInstance 73390
//
// All 8 functions match in C++.
// =============================================================================

#define FILENAME "../gameclasses/generic.cpp"

#include "globals.h"
#include "gameclasses/itemInstances.h"
#include "data/weapondb.h"
#include "data/armordb.h"
#include "data/itemDB.h"
#include "gameclasses/spells.h"
#include "gameclasses/potion.h"
#include "gameclasses/CharStats.h"

u16 potion_prices[24];   // the price of each potion  // PORT: was extern (N64 data block). initial values from ROM 0xE38F0, filled at start-up (port/data_image.h) (size from the N64 layout)

// Set the item up as item `id` (any kind).
void ItemInstance::InitItem(ItemID id) {
    u16 type = ITEMIDTYPE(id);
    if (type == DB_ARMOR) InitArmor(id);
    else if (type == DB_SHIELD) InitArmor(id);   // (two calls: the ROM tests 5 and 6 one by one)
    else if (type == DB_WEAPON) InitWeapon(id);
    else if (type == DB_POTION) InitPotion(id);
    else InitGear(id);
}

// Free the item's stat change and spell.
void ItemInstance::RemoveStatSpell() {
    FREEPTR(statMod, 110);
    // PORT (K10, B05): the charges' spell (malloc_equip_spell's) was never freed: the ROM leaked it every time an
    // item with a spell was thrown away (unequipped, reloaded, used up). FreeChargeSpell is the ROM's own, unused.
    if (spellCharge) FreeChargeSpell(&spellCharge->Spell);
    FREEPTR(spellCharge, 116);
}

// Set the item up as armor or shield `id`.
void ItemInstance::InitArmor(ItemID id) {
    CLEAR(this);
    u8 index = GETINDEX(id);
    ArmorRam* armor = &gArmorDBp->Armor[index];
    this->id = id;
    name = armor->name;
    aspect = armor->aspect;
    price = armor->price;
    if (armor->stat != (s8)STAT_NONE) {
        ALLOC(statMod, 144);
        SetStatMod(statMod, armor->stat, armor->statNum);
    }
    if (armor->spell != SpellInd_NONE) {
        ALLOC(spellCharge, 150);
        malloc_equip_spell(spellCharge, armor->spell, armor->spellLV, armor->SpellCharge);
    }
}

// Set the item up as weapon `id`.
void ItemInstance::InitWeapon(ItemID id) {
    CLEAR(this);
    u8 index = GETINDEX(id);
    WeaponRam* weapon = &gWeaponsDB->weapons[index];
    this->id = id;
    name = weapon->name;
    aspect = weapon->aspect;
    price = weapon->price;
    if (weapon->stat != (s8)STAT_NONE) {
        ALLOC(statMod, 178);
        SetStatMod(statMod, weapon->stat, weapon->statMod);
    }
    if (weapon->spell != SpellInd_NONE) {
        ALLOC(spellCharge, 184);
        malloc_equip_spell(spellCharge, weapon->spell, weapon->spellAmmount, weapon->SpellLV);
    }
}

// Set the item up as potion `id`.
void ItemInstance::InitPotion(ItemID id) {
    CLEAR(this);
    u8 index = GETINDEX(id);
    this->id = id;
    name = potion_names[index];
    price = potion_prices[index];
}

// Set the item up as other gear `id` (rings, amulets, ...).
void ItemInstance::InitGear(ItemID id) {
    CLEAR(this);
    s32 index = search_item_array(id);
    Gear_RAM* gear = &gItemDBp->Gear[index];
    this->id = id;
    name = gear->name;
    aspect = gear->aspect;
    price = gear->price;
    if (gear->stat != -1) {
        ALLOC(statMod, 232);
        SetStatMod(statMod, gear->stat, gear->StatMod);
    }
    if (gear->spell != -1) {
        ALLOC(spellCharge, 238);
        malloc_equip_spell(spellCharge, gear->spell, gear->spellVal1, gear->spellVal2);
    }
}

// The item's price, looked up in its database.
// written this way to match the original: each entry is found as table + byte offset (plain
// table[index] adds the other way round); in the armor and weapon branches the barrier splits
// index * 52 into index * 12 before the table load and the rest after it, as in the ROM.
// Last resort: the table pointers are pinned to the ROM's registers ($4 / $3); without the pins
// local-alloc picks others (8-18 differing lines).
u16 ItemInstance::GetPrice() {
    u16 price;
    u32 type = ITEMIDTYPE(id);
    if (type == DB_ARMOR || type == DB_SHIELD) {
        u16 index = GETINDEX(id);
        ArmorDB* db = gArmorDBp;
        u32 index12 = index * 12;
        COMPILER_BARRIER();
        ArmorRam* table = db->Armor;
        u32 off = (index12 + index) * 4;   // index * sizeof(ArmorRam)
        price = ((ArmorRam *)((u8 *)table + off))->price;
    } else if (type == DB_WEAPON) {
        u16 index = GETINDEX(id);
        WeaponDB* db = gWeaponsDB;
        u32 index12 = index * 12;
        COMPILER_BARRIER();
        WeaponRam* table = db->weapons;
        u32 off = (index12 + index) * 4;   // index * sizeof(WeaponRam)
        price = ((WeaponRam *)((u8 *)table + off))->price;
    } else if (type != DB_POTION) {
        u16 index = search_item_array(id);
        Gear_RAM* table = gItemDBp->Gear;
        u32 off = index * sizeof(Gear_RAM);
        price = ((Gear_RAM *)((u8 *)table + off))->price;
    } else {
        u8 index = GETINDEX(id);
        price = potion_prices[index];
    }
    return price;
}

// Set the number of charges of the item's spell (-1: leave them).
void ItemInstance::SetMagicCharges(s8 charges) {
    if (charges != -1) spellCharge->Charges = charges;   // (Rev 1 doesn't check spellCharge)
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/gameclasses_ItemInstance.inc"
