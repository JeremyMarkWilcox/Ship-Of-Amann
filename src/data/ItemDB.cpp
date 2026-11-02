// =============================================================================
// Data: the item database (gear that is not a weapon, armor or potion)
//
// A table in the cartridge ROM, in 11 groups (one per gear type). Each group
// starts with a small header (how many items it has), followed by its items.
// Init() copies everything into RAM (gItemDBp->Gear) and remembers where each
// group starts (groupStart[group] = index of its first item). The ROM stores some
// 16-bit numbers low byte first, so they are put together by hand here.
//
// Used by: items, shops, inventory.
//
// ROM: 0x6DBE0-0x6DFD0 (Rev 1); yaml name "data/itemdb"
//
// BUILD: data/itemdb 6dbe0   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All functions match. Orphaned only matched once load_db_array_size returns
// void (found with decomp-permuter): an unused return value
// changes which registers GCC picks.
// =============================================================================

#define FILENAME "../data/itemdb.cpp"   // for RomCopy's error messages

#include "port/data_patch.h"
#include "data/itemDB.h"
#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "data/armordb.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const itemDBRom = ROM_PTR(u8, itemDBRom_OFFSET);   // the item table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define GEAR_GROUPS 11

// Read only the sizes and make room for all items (unused by the game).
void ItemDB::Orphaned() {
    int pos = 0;
    load_db_array_size(itemDBRom, &total, (u32*)&pos);
    ALLOCS(Gear, total * sizeof(Gear_RAM), 52);
    u8 first = 0;
    for (u8 i = 0; i < GEAR_GROUPS; i++) {
        load_db_array_size(itemDBRom, totalPerGear + i, (u32*)&pos);
        groupStart[i] = first;
        first += totalPerGear[i];
        pos += totalPerGear[i] * sizeof(Gear_Rom);   // skip the group's items
    }
}

// Copy item `index` from the ROM table (at byte offset *pos) into RAM.
void ItemDB::LoadItem(u8 index, int* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        Gear_Rom rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    Gear_RAM* item = Gear + index;
    int p = *pos;
    ROMCOPYS(&buf.rom, itemDBRom + p, sizeof(Gear_Rom), 79);
    memcpy(item->name, &buf.rom, 20);
    item->name[20] = '\0';
    item->ID = (ItemID)(buf.rom.ID.id + (buf.rom.ID.type << 8));
    item->exp_multi = (u16)(buf.rom.ExpMulti[0] + (buf.rom.ExpMulti[1] << 8));
    item->damage = buf.rom.damage;
    item->Protection = buf.rom.Protection;
    item->STR = buf.rom.required_STR;
    item->INT = buf.rom.Required_INT;
    item->price = (u16)(buf.rom.price[0] + (buf.rom.price[1] << 8));
    item->aspect = buf.rom.Aspect;
    item->stat = buf.rom.stat;
    item->StatMod = buf.rom.statMod;
    item->skill = buf.rom.Skill;
    item->SkillMod = buf.rom.SkillMod;
    item->spell = getRomEquipSpell(buf.rom.Spell.type << 8 | buf.rom.Spell.id);
    item->spellVal1 = buf.rom.spellvalue;
    item->spellVal2 = buf.rom.SpellValue2;
    item->magic = getRomEquipSpell(buf.rom.Magic.type << 8 | buf.rom.Magic.id);
    item->magicAmmount = buf.rom.MagicAmmount;
    item->elementResist = buf.rom.ElementResist;
    *pos = p + sizeof(Gear_Rom);
    item->ResistPercent = (float)buf.rom.ResistPercent * 0.25f;   // stored in quarters
    Port_PatchItemName(item->ID, item->name);   // PORT (U8): fixes to item names (port/data_patch.h)
}

// Load the whole item table into RAM, group by group.
void ItemDB::Init() {
    int pos = 0;
    load_db_array_size(itemDBRom, &total, (u32*)&pos);
    ALLOCS(Gear, total * sizeof(Gear_RAM), 356);
    u8 next = 0;
    for (u8 i = 0; i < GEAR_GROUPS; i++) {
        load_db_array_size(itemDBRom, totalPerGear + i, (u32*)&pos);
        groupStart[i] = next;
        for (u8 j = 0; j < totalPerGear[i]; j++, next++) LoadItem(next, &pos);
    }
}

// Release the table again.
void ItemDB::Free() {
    HFREE(Gear, 381);
}
