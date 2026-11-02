// =============================================================================
// Data: the armor database (body armor and shields)
//
// A table in the cartridge ROM in two groups: first the body armors, then the
// shields. Each group starts with a small header (how many it has). Init()
// copies every record into RAM (gArmorDBp->Armor) in the game's own layout.
// The ROM stores 16-bit numbers low byte first, so they are put together by
// hand. GetBorg5() tells which 3D model a shield uses.
//
// Used by: items, inventory, shops, characters.
//
// ROM: 0x6BA50-0x6BFC0 (Rev 1); yaml name "data/armordb"
// =============================================================================
// BUILD: data/armordb 6ba50

#define FILENAME "../data/armordb.cpp"   // for RomCopy's error messages

#include "globals.h"
#include "data/armordb.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "gameclasses/spells.h"
#include "borg/Borgindecies.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets
#include "port/data_patch.h"

static u8* const armorDBROM = ROM_PTR(u8, armorDBROM_OFFSET);   // the armor table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Read only the table's sizes and make room for it (unused by the game).
void ArmorDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(armorDBROM, &total, &pos);
    ALLOCS(Armor, total * sizeof(ArmorRam), 52);
    load_db_array_size(armorDBROM, &armors, &pos);
    pos += armors * sizeof(ArmorRom);   // skip the body armors
    load_db_array_size(armorDBROM, &sheilds, &pos);
}

// The spell database index of spell `id` (SpellInd_NONE for none).
s8 getRomEquipSpell(ItemID id) {
    if (!id) return SpellInd_NONE;
    for (u16 i = 0; i < gSpellDBp->Total; i++) {
        if (gSpellDBp->spells[i].Id == id) return i;
    }
    return SpellInd_NONE;
}

// Copy armor `index` from the ROM table (at byte offset *pos) into RAM.
void ArmorDB::Load(u8 index, u32* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        ArmorRom rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    ArmorRam* armor = Armor + index;
    u32 p = *pos;
    ROMCOPYS(&buf.rom, armorDBROM + p, sizeof(ArmorRom), 102);
    memcpy(armor->name, &buf.rom, 23);
    armor->name[23] = '\0';
    armor->ID = (ItemID)(buf.rom.id.id + buf.rom.id.type * 0x100);
    armor->slot = buf.rom.slot;
    armor->defence = buf.rom.Defence;
    armor->protection = buf.rom.protection;
    armor->dex = buf.rom.dex;
    armor->rom0x1d = buf.rom.unk0x1d;
    armor->stealth = buf.rom.stealth;
    armor->price = buf.rom.price[0] + buf.rom.price[1] * 0x100;
    armor->expBonus = buf.rom.expBonus;
    armor->aspect = buf.rom.aspect;
    armor->stat = buf.rom.stat;
    armor->statNum = buf.rom.statNum;
    armor->skill = buf.rom.skill;
    armor->skillNum = buf.rom.skillNum;
    armor->spell = getRomEquipSpell(buf.rom.spell.type << 8 | buf.rom.spell.id);
    armor->spellLV = buf.rom.SpellLV;
    armor->SpellCharge = buf.rom.spellCharge;
    armor->magic = getRomEquipSpell(buf.rom.magic.type << 8 | buf.rom.magic.id);
    armor->magicLV = buf.rom.magicLV;
    armor->element = buf.rom.Element;
    armor->resistpercent = buf.rom.ElementResist * 0.25f;   // stored in quarters
    Port_PatchArmor(armor);   // PORT (sweep 2): the Chaos Shield's price (port/data_patch.h)
    *pos = p + sizeof(ArmorRom);
}

// Load only the armor whose list entry is `id` (unused by the game).
void ArmorDB::Orphaned2(u16 id) {
    u32 pos;
    for (u8 i = 0; i < total; i++) {
        if (ArmorList[i] == (u8)id) {
            pos = i * sizeof(ArmorRom) + 8;                     // after the first header
            if (armors <= i) pos = i * sizeof(ArmorRom) + 12;   // and the shields' header
            Load(i, &pos);
            return;
        }
    }
}

// Load the whole armor table into RAM: the body armors, then the shields.
void ArmorDB::Init() {
    u32 pos = 0;
    load_db_array_size(armorDBROM, &total, &pos);
    ALLOCS(Armor, total * sizeof(ArmorRam), 410);
    u8 next = 0;
    load_db_array_size(armorDBROM, &armors, &pos);
    u8 count = armors;
    u8 i;
    for (i = 0; i < count; i++, next++) Load(next, &pos);
    load_db_array_size(armorDBROM, &sheilds, &pos);
    count = sheilds;
    for (i = 0; i < count; i++, next++) Load(next, &pos);
}

// Release the table again.
void ArmorDB::Free() {
    HFREE(Armor, 455);
}

// The model (Borg5 index) of shield `id`.
u32 ArmorDB::GetBorg5(ItemID id) {
    u32 model;
    switch (GETINDEX(id)) {
        case ArmorInd_ShieldSheridan: model = BORG5_ShieldSheridan; break;
        case ArmorInd_ShieldStardrake: model = BORG5_ShieldStardrake; break;
        case ArmorInd_ShieldTurtle: model = BORG5_ShieldTurtle; break;
        case ArmorInd_ShieldMoon: model = BORG5_ShieldMoon; break;
        case ArmorInd_ShieldSun: model = BORG5_ShieldSun; break;
        case ArmorInd_ShieldScorpion: model = BORG5_ShieldScorpion; break;
        case ArmorInd_ShieldBuckler: model = BORG5_ShieldBuckler; break;
        case ArmorInd_ShieldSmall: model = BORG5_ShieldSmall; break;
        case ArmorInd_ShieldLarge: model = BORG5_ShieldLarge; break;
        case ArmorInd_ShieldKite: model = BORG5_ShieldKite; break;
        case ArmorInd_ShieldTower: model = BORG5_ShieldTower; break;
        case ArmorInd_ShieldHeater: model = BORG5_ShieldHeater; break;
        case ArmorInd_ShieldBronze: model = BORG5_ShieldBronze; break;
        case ArmorInd_ShieldJundar: model = BORG5_ShieldJundar; break;
        case ArmorInd_ShieldSpirit: model = BORG5_ShieldSpirit; break;
        case ArmorInd_ShieldHoplite: model = BORG5_ShieldHoplite; break;
        case ArmorInd_ShieldChaos: model = BORG5_ShieldChaos; break;
        default: model = BORG5_ShieldNONE;   // the Crab, Wight and Dryad shields have no model
    }
    return model;
}
