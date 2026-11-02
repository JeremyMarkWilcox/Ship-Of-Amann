// =============================================================================
// Data: the chest (loot) database
//
// A table in the cartridge ROM of loot categories: for each, how much gold a
// chest holds, the chances of armor or weapon drops, a reagent (spice, herb or
// gemstone) and up to six more items with their chances and amounts. Init()
// copies the table into RAM (gChestDBp->lootCat). get_chest_loot() rolls the
// dice for one chest and fills it.
//
// Used by: chests and other containers in the world, combat loot.
//
// ROM: 0x6BFC0-0x6C570 (Rev 1); yaml name "data/chestdb"
// =============================================================================
// BUILD: data/chestdb 6bfc0

#define FILENAME "../data/chestdb.cpp"   // for RomCopy's error messages

#include "globals.h"
#include "data/chestdb.h"
#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "borg/borg9/b9voxel.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const chestdb = ROM_PTR(u8, chestdb_OFFSET);   // the loot table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define ITEM_DROPS 6
#define DROPS_WITH_AMOUNT 2   // the first two item drops have an amount range

// Read only the table's size and make room for it (unused by the game).
void ChestDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(chestdb, &total, &pos);
    ALLOCS(lootCat, total * sizeof(Loot_RAM), 54);
}

// Copy loot category `index` from the ROM table (at byte offset *pos) into RAM.
void ChestDB::Load(u8 index, u32* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        loot_ROM rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    u32 p = *pos;
    Loot_RAM* loot = lootCat + index;
    ROMCOPYS(&buf.rom, chestdb + p, sizeof(loot_ROM), 71);
    memcpy(loot, &buf.rom, 20);
    loot->Name[20] = '\0';
    loot->ID = (ItemID)(buf.rom.ID.id + buf.rom.ID.type * 0x100);
    loot->GoldLo = buf.rom.goldLo[0] + buf.rom.goldLo[1] * 0x100;
    loot->GoldHi = buf.rom.goldHi[0] + buf.rom.goldHi[1] * 0x100;
    loot->armorDrop = buf.rom.armorDrop[0];
    loot->sheildDrop = buf.rom.armorDrop[1];
    memcpy(loot->weaponDrop, buf.rom.WeaponDrop, 3);
    loot->reagentchance = buf.rom.reagentPercent;
    loot->reagentLlo = buf.rom.reagentRange[0];
    loot->reagentHi = buf.rom.reagentRange[1];
    u8 at = 34;   // byte cursor through the record: the item drops start here
    for (u8 i = 0; i < ITEM_DROPS; i++) {
        u8 lo = at++;
        u8 hi = at++;
        u8 chance = at++;
        loot->itemDrops[i] = (ItemID)(buf.space[lo] + buf.space[hi] * 0x100);
        loot->itemDropChances[i] = buf.space[chance];
        if (i < DROPS_WITH_AMOUNT) {
            u8 min = at++;
            u8 max = at++;
            loot->itemLo[i] = buf.space[min];
            loot->itemHi[i] = buf.space[max];
        }
    }
    *pos = p + sizeof(loot_ROM);
}

// Load only the loot category whose list entry is `id` (unused by the game).
void ChestDB::Orphaned2(u16 id) {
    u32 pos;
    for (u8 i = 0; i < total; i++) {
        if (lootList[i] == id) {
            pos = i * sizeof(loot_ROM) + 4;   // after the table's header
            Load(i, &pos);
            return;
        }
    }
}

// Roll for one loot slot: with `chance` percent, put `item` into slot `slot`
// of the chest (an amount from `lo` to `hi` if `isMulti`, else 1). Returns
// the next free slot.
u8 item_chances(container_Dat* chest, u8 chance, u8 lo, u8 hi, u8 slot, ItemID item, u32 isMulti) {
    if (chance && RollD(1, 100) <= chance) {
        s16* drop = (s16*)chest->lootCatDrop[slot++];   // item, amount (PORT: explicit cast, as GCC converted it)
        drop[1] = 1;
        drop[0] = item;
        if (isMulti) drop[1] = rand_range(lo, hi);
    }
    return slot;
}

// Fill `chest` with gold and items from its loot category.
void get_chest_loot(ChestDB* db, container_Dat* chest) {
    Loot_RAM* loot = &db->lootCat[GETINDEX(chest->LootCat)];
    chest->Gold = rand_range(loot->GoldLo, loot->GoldHi) << 1;
    u8 slot = item_chances(chest, loot->reagentchance, loot->reagentLlo, loot->reagentHi, 0,
                           itemID_array[(u8)rand_range(ItemInd_Spice, ItemInd_Gemstone)], true);
    for (u16 i = 0; i < ITEM_DROPS; i++) {
        // PORT: itemLo/itemHi hold only the first DROPS_WITH_AMOUNT drops; the ROM read past them for the rest
        // (the values unused: item_chances reads the range only with an amount). Reading past an array is undefined
        // behaviour an optimiser may use to cut this loop to 2 drops, so the rest get 0 (the same rolls).
        bool withAmount = i < DROPS_WITH_AMOUNT;
        slot = item_chances(chest, loot->itemDropChances[i], withAmount ? loot->itemLo[i] : 0,
                            withAmount ? loot->itemHi[i] : 0, slot, loot->itemDrops[i], withAmount);
    }
}

// Load the whole loot table into RAM.
void ChestDB::Init() {
    u32 pos = 0;
    load_db_array_size(chestdb, &total, &pos);
    ALLOCS(lootCat, total * sizeof(Loot_RAM), 357);
    for (u8 i = 0; i < total; i++) Load(i, &pos);
}

// Release the table again.
void ChestDB::Free() {
    HFREE(lootCat, 371);
}
