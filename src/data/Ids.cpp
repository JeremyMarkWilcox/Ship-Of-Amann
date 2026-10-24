// =============================================================================
// Data: item IDs -> database entries and 3D models
//
// An ItemID is 16 bits: the high byte says which database the thing is in
// (ITEMIDTYPE: weapon, armor, spell, entity, ...), the low byte which entry.
// The functions here turn an ID into the entry's position in its database
// (GetIDIndex), and find the 3D model ("Borg 5") used to show it.
//
// Used by: inventory, shops, combat, the item and spell databases.
//
// ROM: 0x6D5E0-0x6DBE0 (Rev 1); yaml name "data/ids"
// BUILD: data/ids 6d5e0   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All 10 functions match. Notes: local arrays need STACK_PAD (64-byte stack
// slots); the tables inside functions are Rev 1's (read from the ROM: they
// differ from the older game's); GetIDIndex returns u8 and the Borg-model
// functions return s32 (-1 = none).
// =============================================================================

#include "data/itemDB.h"
#include "gameclasses/entity.h"
#include "data/armordb.h"
#include "data/chestdb.h"
#include "data/weapondb.h"
#include "data/dialougEnt.h"
#include "gameclasses/spells.h"

// Weapons that have a 3D model, by weapon index, ended by 0xFF
// (defined with the other data globals; see src/pending_globals/).
extern u8 weapons_with_borg5[];
// Items that have a 3D model, by item index, ended by 0xFFFF.
u16 items_with_borg5[14];  // PORT: was extern (N64 data block). initial values from ROM 0xE35A4, filled at start-up (port/data_image.h) (size from the N64 layout)

// Is `id` one of the map items?
u8 ItemIsMap(ItemID id) {
    if (ITEMIDTYPE(id) == DB_MISC) {
        // (Rev 1's list; the older game had 14, 21 and 23 instead of 26-29 and 31)
        u16 MapItemIds[] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 20, 26, 27, 28, 29, 31, 32, 0};
        STACK_PAD(MapItemIds);
        for (u8 i = 0; MapItemIds[i] != 0; i++) {
            if ((id & 0xFF) == MapItemIds[i]) return true;
        }
    }
    return false;
}

// Position of `id` in `list` (of `total` entries), or -1.
int getIDIndex_sub(u8* list, u32 total, u8 id) {
    for (u32 i = 0; i < total; i++) {
        if (list[i] == id) return i;
    }
    return -1;
}

// The position of `x` in its database, or 0 if the ID is unknown.
// (The debug build stopped with an error screen here; the retail game
// doesn't, and `file`/`line` are unused.)
u8 GetIDIndex(ItemID x, char* file, u32 line) {
    u8 id = IDInd(x);
    s32 found = -1;
    switch (ITEMIDTYPE(x)) {
    case DB_CHEST:
        found = getIDIndex_sub(lootList, gChestDBp->total, id);
        break;
    case DB_DIALOUGEENTITY:
        found = getIDIndex_sub(DialougEntList, gDialogEntityDBp->total, id);
        break;
    case DB_ENTITY:
        found = getIDIndex_sub(entityList, gEntityDB->total, id);
        break;
    case DB_SPELL:
        found = getIDIndex_sub(SpellList, gSpellDBp->Total, id);
        break;
    case DB_ARMOR:
    case DB_SHIELD:
        found = getIDIndex_sub(ArmorList, gArmorDBp->total, id);
        break;
    case DB_WEAPON:
        found = getIDIndex_sub(weaponList, gWeaponsDB->Total, id);
        break;
    case DB_POTION:
    case 21:
    case 22:
    case 23:
    case 24:
        found = id;      // these IDs are already their own index
        break;
    }
    if (found != -1) return (u8)found;
    return 0;
}

// Position of item `id` in the item list (only for the plain item types), or 0.
u16 search_item_array(ItemID id) {
    switch (ITEMIDTYPE(id)) {
    case DB_MISC:
    case DB_HELMET:
    case DB_CLOAK:
    case DB_GLOVE:
    case DB_RING:
    case DB_WAND:
    case DB_BELT:
    case DB_BOOTS:
    case DB_SCROLL:
    case DB_KEYITEM:
    case DB_AMULET:
        for (u16 i = 0; i < gItemDBp->total; i++) {
            if (itemID_array[i] == id) return i;
        }
    }
    return 0;
}

// The item ID whose low byte is `index`, or 0 (unused by the game).
ItemID FindItemIDByIndex(u8 index) {
    for (u16 i = 0; i < gItemDBp->total; i++) {
        if ((itemID_array[i] & 0xFF) == index) return itemID_array[i];
    }
    return 0;
}

// The 3D model of weapon number `index`, or -1.
s32 Weapon_borg5_lookup(u8 index) {
    u16 weapon_borg5_ID[] = {
        BORG5_WeaponSpellbreakerAxe, BORG5_WeaponGiantAxe,       BORG5_WeaponLizardKingAxe,   BORG5_WeaponBloodAxe,
        BORG5_WeaponGloryMace,       BORG5_WeaponMorningStar,    BORG5_WeaponJesterMace,      BORG5_WeaponMace,
        BORG5_WeaponChaosFlameblade, BORG5_WeaponChaosMaul,      BORG5_WeaponElishevaSythe,   BORG5_WeaponSythe,
        BORG5_WeaponChaosSythe,      BORG5_WeaponBattleAxe,      BORG5_WeaponClub,            BORG5_WeaponMaul,
        BORG5_WeaponGreatAxe,        BORG5_WeaponWarhammer,      BORG5_WeaponAccuracyBow,     BORG5_WeaponThunderBow,
        BORG5_WeaponLongBow,         BORG5_WeaponShieldBow,      BORG5_WeaponHunterBow,       BORG5_WeaponHeartseekerBow,
        BORG5_WeaponGreatBow,        BORG5_WeaponShortBow,       BORG5_WeaponThrowingIron,    BORG5_WeaponDragonFang,
        BORG5_WeaponChaosStaffRev1,  BORG5_WeaponChaosStaffRev1, BORG5_WeaponBreklorFirestaff,BORG5_WeaponLugashStaff,
        BORG5_WeaponStaff,           BORG5_WeaponEhudStaff,      BORG5_WeaponArchmageStaff,   BORG5_WeaponPike,
        BORG5_WeaponPoleaxe,         BORG5_WeaponSpear,          BORG5_WeaponSwordMight,      BORG5_WeaponEnchBlade,
        BORG5_WeaponFiredrakeFangRev1, BORG5_WeaponIceStiletto,    BORG5_WeaponSwordTrahern,    BORG5_WeaponWarfang,
        BORG5_WeaponSwordLodin,      BORG5_WeaponStealthBlade,   BORG5_WeaponDagger,          BORG5_WeaponSheridan,
        BORG5_WeaponBroadsword,      BORG5_WeaponChaosSword,     BORG5_WeaponGreatsword,      BORG5_WeaponLongsword,
        BORG5_WeaponGladius,         BORG5_WeaponSabre,          BORG5_WeaponTanto,           BORG5_WeaponShortSword,
        BORG5_WeaponCyclopsHurlstar, BORG5_WeaponDartDistance,   BORG5_WeaponPoisonDart,      BORG5_WeaponHatchet,
        BORG5_WeaponJavelin,         BORG5_WeaponThrowingKnife,  BORG5_WeaponIronWoodStaff,   BORG5_WeaponLightreaver,
        BORG5_WeaponHockeyStick,     BORG5_WeaponCyclopsCulb,    -1};
    STACK_PAD(weapon_borg5_ID);
    for (u16 i = 0; weapons_with_borg5[i] != 0xFF; i++) {
        if (weapons_with_borg5[i] == index) return weapon_borg5_ID[i];
    }
    return -1;
}

// The 3D model of a weapon.
s32 GetWeaponBorg5(ItemID id) {
    return Weapon_borg5_lookup(GETINDEX(id));
}

// The 3D model of an armor or shield, or -1.
s32 GetArmorBorg5(ItemID id) {
    u32 model = gArmorDBp->GetBorg5(id);
    if (model == BORG5_ShieldNONE) return -1;
    return model;
}

// The 3D model of a plain item, or -1.
s32 ItemBorg5Search(ItemID id) {
    u16 index = search_item_array(id);
    u16 itemBorgs[] = {
        BORG5_LetterTxomin, BORG5_GwerniaBannerItem, BORG5_HornKynon,
        BORG5_HatKendall,   BORG5_Stormbreaker,      BORG5_HasteAmulet, -1};
    STACK_PAD(itemBorgs);
    for (u16 i = 0; items_with_borg5[i] != (u16)-1; i++) {
        if (items_with_borg5[i] == index) return itemBorgs[i];
    }
    return -1;
}

// The 3D model of anything with an ItemID, or -1.
s32 get_item_borg5(ItemID id) {
    u8 type = ITEMIDTYPE(id);
    if (type <= DB_DIALOUGEENTITY) {
        // one model getter per database type (NULL: no models)
        s32 (*modelGetters[])(ItemID) = {
            NULL, ItemBorg5Search, NULL, NULL, NULL, GetArmorBorg5, GetArmorBorg5,
            GetWeaponBorg5, NULL, ItemBorg5Search, ItemBorg5Search, ItemBorg5Search, ItemBorg5Search,
            ItemBorg5Search, ItemBorg5Search, ItemBorg5Search, NULL, ItemBorg5Search, ItemBorg5Search,
            ItemBorg5Search, NULL};
        STACK_PAD(modelGetters);
        if (modelGetters[type]) return modelGetters[type](id);
    }
    return -1;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/data_Ids.inc"
