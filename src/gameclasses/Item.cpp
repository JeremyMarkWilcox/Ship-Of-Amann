// =============================================================================
// Game classes: items in hand (item instances and a character's gear)
//
// Makes the "instance" of an item from its database record: a weapon, armor
// piece or other gear gets its stats plus the extra parts it may carry (a
// skill bonus, a spell enchantment, an element resistance), each its own
// small allocation; clear_weapon_effects frees those parts again. CharGear is
// a character's list of worn gear (rings, amulets, ...): fixed slots of item
// instances.
// (The original file name was ../gameclasses/item.cpp.)
//
// Used by: characters (entity), inventories, shops, save games.
//
// ROM: 0x749E0-0x75210 (Rev 1); yaml name "gameclasses/item"
// BUILD: gameclasses/item 749e0
// =============================================================================

#define FILENAME "../gameclasses/item.cpp"

#include "globals.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/entity.h"
#include "data/armordb.h"
#include "data/weapondb.h"
#include "data/itemDB.h"
#include "gameclasses/potion.h"

// Make the instance of item `id` in `item` (any kind of item).
void make_temp_item(GearInstance* item, ItemID id) {
    CLEAR(item);
    item->base.id = id;
    switch ((u16)ITEMIDTYPE(id)) {
        case DB_ARMOR:
        case DB_SHIELD: make_temp_armor_2((ArmorInstance*)item); break;
        case DB_WEAPON: make_temp_weapon_2((WeaponInstance*)item); break;
        case DB_POTION: pass_to_make_temp_potion(&item->base); break;
        default: make_GearInstance_2(item);
    }
}

// Free the extra parts of an item instance (stat bonus, skill bonus, spell, resistance).
void clear_weapon_effects(WeaponInstance* item) {
    item->base.RemoveStatSpell();
    FREEPTR(item->SkillMod, 79);
    if (item->enchantment) {
        TempEnchant::StopSpellVisual(item->enchantment);
        FREE(item->enchantment, 86);
    }
    FREEPTR(item->resist, 92);
}

// Make an armor or shield instance (its id is already set).
void make_temp_armor_2(ArmorInstance* armor) {
    armor->base.InitArmor(armor->base.id);
    ArmorRam* rec = &gArmorDBp->Armor[GETINDEX(armor->base.id)];
    if (rec->skill != (s8)SKILL_NONE) {
        ALLOC(armor->skillmod, 116);
        SetStatMod2(armor->skillmod, rec->skill, rec->skillNum);
    }
    if (rec->magic != SpellInd_NONE) {
        ALLOC(armor->enchantment, 123);
        TempEnchant::Init(armor->enchantment, rec->magic, rec->magicLV, -1, rec->magicLV, 0);
    }
    if (rec->element != ELEMENT_NONE) {
        ALLOC(armor->resist, 130);
        armor->resist->element = rec->element;
        armor->resist->percent = rec->resistpercent;
    }
}

// Make a weapon instance (its id is already set).
void make_temp_weapon_2(WeaponInstance* weapon) {
    weapon->base.InitWeapon(weapon->base.id);
    WeaponRam* rec = &gWeaponsDB->weapons[GETINDEX(weapon->base.id)];
    if (rec->Skill != (s8)SKILL_NONE) {
        ALLOC(weapon->SkillMod, 155);
        SetStatMod2(weapon->SkillMod, rec->Skill, rec->SkillMod);
    }
    if (rec->spell2 != SpellInd_NONE) {
        ALLOC(weapon->enchantment, 162);
        TempEnchant::Init(weapon->enchantment, rec->spell2, rec->Spell2Ammount, -1, rec->Spell2Ammount, 0);
    }
    if (rec->elementResist != ELEMENT_NONE) {
        ALLOC(weapon->resist, 169);
        weapon->resist->element = rec->elementResist;
        weapon->resist->percent = rec->ResistPercent;
    }
}

// Make a gear instance (rings, amulets, ...; its id is already set).
void make_GearInstance_2(GearInstance* gear) {
    gear->base.InitGear(gear->base.id);
    Gear_RAM* rec = &gItemDBp->Gear[search_item_array(gear->base.id)];
    gear->damage = rec->damage;
    gear->Protection = rec->Protection;
    gear->STR = rec->INT;   // (swapped in the game)
    gear->INT = rec->STR;
    if (rec->skill != (s8)SKILL_NONE) {
        ALLOC(gear->skillMod, 198);
        SetStatMod2(gear->skillMod, rec->skill, rec->SkillMod);
    }
    if (rec->magic != SpellInd_NONE) {
        ALLOC(gear->enchantment, 205);
        TempEnchant::Init(gear->enchantment, rec->magic, rec->magicAmmount, -1, rec->magicAmmount, 0);
    }
    if (rec->elementResist != ELEMENT_NONE) {
        ALLOC(gear->resist, 212);
        gear->resist->element = rec->elementResist;
        gear->resist->percent = rec->ResistPercent;
    }
}

// Make a potion instance (its id is already set).
void pass_to_make_temp_potion(ItemInstance* item) { item->InitPotion(item->id); }

// Make an empty gear list with `slots` slots.
void CharGear::Init(u8 slots) {
    usedItems = 0;
    maxItems = slots;
    ALLOCS(pItem, slots * sizeof(GearInstance*), 243);
    N64memset(pItem, 0, slots * sizeof(GearInstance*));
}

// Free the list and its items.
void CharGear::Free() {
    if (pItem == NULL) return;
    for (u32 i = 0; i < maxItems; i++) {
        if (pItem[i]) {
            clear_weapon_effects((WeaponInstance*)pItem[i]);
            FREE(pItem[i], 268);
        }
    }
    FREE(pItem, 273);
}

// Put on gear `id` in a free slot; false if there is none.
bool CharGear::AddItem(ItemID id) {
    if (!HasRoom(id)) return false;
    s32 index = FindFreeSlot();
    if (index == -1) return false;
    ALLOCL(pItem[index], 294);
    make_temp_item(pItem[index], id);
    usedItems++;
    return true;
}

// Is a slot free?
bool CharGear::HasRoom(ItemID id) {
    if (pItem == NULL) return false;
    if (usedItems == maxItems) return false;
    return FindFreeSlot() != -1;
}

// The first free slot, or -1.
s32 CharGear::FindFreeSlot() {
    for (u32 i = 0; i < maxItems; i++) {
        if (!pItem[i]) return i;
    }
    return -1;
}

// The ID of the `count`th item of item type `type` worn (count from 1), or 0.
ItemID CharGear::GetEquippedOfType(u8 type, s32 count) {
    if (!usedItems) return 0;
    for (u32 i = 0; i < maxItems; i++) {
        if (pItem[i] && ITEMIDTYPE(pItem[i]->base.id) == type) {
            if (!--count) return pItem[i]->base.id;
        }
    }
    return 0;
}

// Take off the item in slot `slot`.
void CharGear::RemoveItem(u8 slot) {
    if (pItem && pItem[slot]) {
        clear_weapon_effects((WeaponInstance*)pItem[slot]);
        HFREE(pItem[slot], 389);
        pItem[slot] = NULL;
        usedItems--;
    }
}

// The slot of gear `id`, or 0xFFFF.
u16 CharGear::GetSlotByID(ItemID id) {
    if (pItem == NULL) return -1;
    for (u8 i = 0; i < maxItems; i++) {
        if (pItem[i] && pItem[i]->base.id == id) return i;
    }
    return -1;
}
