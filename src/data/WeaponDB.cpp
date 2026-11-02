// =============================================================================
// Data: the weapon database
//
// A table in the cartridge ROM in 11 groups (one per weapon class: bite,
// breath, claw, hafted, missile, pole, spit, sting, sword, thrown, tusk). Each
// group starts with a small header (how many weapons it has). Init() copies
// every weapon into RAM (gWeaponsDB->weapons) and remembers where each class
// starts (Types2[class] = index of its first weapon). The ROM stores 16-bit
// numbers low byte first, so they are put together by hand.
//
// Used by: items, inventory, shops, combat.
//
// ROM: 0x6E750-0x6EB90 (Rev 1); yaml name "data/weapondb"
// =============================================================================
// BUILD: data/weapondb 6e750

#define FILENAME "../data/weapondb.cpp"   // for RomCopy's error messages

#include "globals.h"
#include "data/weapondb.h"
#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "data/armordb.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/data_patch.h"

static u8* const weaponDBROM = ROM_PTR(u8, weaponDBROM_OFFSET);   // the weapon table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define WEAPON_CLASSES 11

// Read only the table's sizes and make room for it (unused by the game).
void WeaponDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(weaponDBROM, &Total, &pos);
    ALLOCS(weapons, Total * sizeof(WeaponRam), 52);
    u8 first = 0;
    for (u8 i = 0; i < WEAPON_CLASSES; i++) {
        load_db_array_size(weaponDBROM, Types + i, &pos);
        Types2[i] = first;
        first += Types[i];
        pos += Types[i] * sizeof(Weapon_ROM);   // skip the class's weapons
    }
}

// Copy weapon `index` from the ROM table (at byte offset *pos) into RAM.
void WeaponDB::Load(u8 index, int* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        Weapon_ROM rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    WeaponRam* weapon = weapons + index;
    int p = *pos;
    ROMCOPYS(&buf.rom, weaponDBROM + p, sizeof(Weapon_ROM), 78);
    memcpy(weapon->name, &buf.rom, 21);
    weapon->name[21] = '\0';
    weapon->ID = (ItemID)(buf.rom.ID.id + buf.rom.ID.type * 0x100);
    weapon->wepClass = buf.rom.WeaponType;
    weapon->ReqSTR = buf.rom.Required_Strength;
    weapon->Hit = buf.rom.Hit;
    weapon->damage = buf.rom.damage;
    weapon->price = buf.rom.Price[0] + buf.rom.Price[1] * 0x100;
    weapon->SpellLV = buf.rom.SpellLV;
    weapon->Range = buf.rom.Range;
    int range = weapon->Range * 5 / 3;   // the ROM's ranges are 3/5 of the real ones
    if (range > 0xFF) range = 0xFF;
    weapon->Range = range;
    weapon->Animation = buf.rom.Animation;
    weapon->EXPMod = buf.rom.EXPMod;
    weapon->element = buf.rom.Element;
    weapon->aspect = buf.rom.aspect;
    weapon->stat = buf.rom.StatEnhanced;
    weapon->statMod = buf.rom.StatAmmount;
    weapon->Skill = buf.rom.enhanced;
    weapon->SkillMod = buf.rom.ammount;
    weapon->spell = getRomEquipSpell(buf.rom.Spell.id + buf.rom.Spell.type * 0x100);
    weapon->spellAmmount = buf.rom.spellAmmount;
    weapon->ram0x2a = buf.rom.unk0x2a;
    weapon->spell2 = getRomEquipSpell(buf.rom.Magic.id + buf.rom.Magic.type * 0x100);
    weapon->Spell2Ammount = buf.rom.MagicAmmount;
    weapon->elementResist = buf.rom.ResistElement;
    *pos = p + sizeof(Weapon_ROM);
    weapon->ResistPercent = buf.rom.ResistPercent * 0.25f;   // stored in quarters
    Port_PatchWeapon(weapon);   // PORT (sweep 2): the Throwing Iron's range (port/data_patch.h)
}

// Load the whole weapon table into RAM, class by class.
void WeaponDB::Init() {
    u32 pos = 0;
    load_db_array_size(weaponDBROM, &Total, &pos);
    ALLOCS(weapons, Total * sizeof(WeaponRam), 378);
    u8 next = 0;
    for (u8 i = 0; i < WEAPON_CLASSES; i++) {
        load_db_array_size(weaponDBROM, Types + i, &pos);
        Types2[i] = next;
        for (u8 j = 0; j < Types[i]; j++, next++) Load(next, (int*)&pos);
    }
}

// Release the table again.
void WeaponDB::Free() {
    HFREE(weapons, 403);
}
