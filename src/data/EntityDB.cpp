// =============================================================================
// Data: the entity database (characters and monsters)
//
// A table in the cartridge ROM with one 136-byte record per character or
// monster: name, skills, stats, weapons, spells, armor, resistances,
// experience and loot. The table is split into 7 groups (categories). Init()
// copies every record into RAM (gEntityDB->entities) in the game's own
// layout. The ROM stores item IDs low byte first, so they are swapped.
// The other functions look up extra values for an entity (model, portrait,
// size, ...) in the gEntityExtras table, or in the dialogue entity table for
// the simple characters of conversations (signs, animals).
//
// Used by: characters (entity), party, combat, dialogue, the world.
//
// ROM: 0x6C7D0-0x6D5E0 (Rev 1); yaml name "data/EntityDB"
// BUILD: data/EntityDB 6c7d0
//
// All 20 functions match in C++.
// =============================================================================

#define FILENAME "../data/entitydb.cpp"   // for RomCopy's error messages

#include "include_rom.h"
#include "globals.h"
#include "gameclasses/entity.h"
#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "data/dialougEnt.h"
#include "borg/Borgindecies.h"
#include "lib/stringN64.h"
#include "engine/crash.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const entityDBROM = ROM_PTR(u8, entityDBROM_OFFSET);   // the entity table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define ENTITY_GROUPS 7

// Read only the table's sizes and make room for it (unused by the game).
void EntityDB::OldInit() {
    u32 pos = 0;
    load_db_array_size(entityDBROM, &total, &pos);
    ALLOCS(entities, total * sizeof(EntityRAM), 669);
    u8 first = 0;
    for (u8 i = 0; i < ENTITY_GROUPS; i++) {
        load_db_array_size(entityDBROM, catSizes + i, &pos);
        unk[i] = first;
        first += catSizes[i];
        pos += catSizes[i] * sizeof(Entity_ROM);   // skip the group's records
    }
}

// Read an item ID stored low byte first. 0 means "none".
s16 ItemDB_SwapEndian(u8* bytes) {
    u16 id = bytes[1] << 8 | bytes[0];
    if (id == 0) return Item_NONE;
    return id;
}

// Copy entity `index` from the ROM table (at byte offset *pos) into RAM.
void EntityDB::Load(u8 index, s32* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        Entity_ROM rom;
        u8 space[ROMCOPY_BUFFER * 3];
    } buf;
    EntityRAM* ent = entities + index;
    s32 p = *pos;
    ROMCOPYS(&buf.rom, entityDBROM + p, sizeof(Entity_ROM), 704);
    memcpy(ent->Name, &buf.rom, 20);
    ent->Name[20] = '\0';
    ent->Category = buf.rom.category;
    ent->ID = (ItemID)(buf.rom.id.id + buf.rom.id.type * 0x100);
    ent->rom0x2b = buf.rom.unk0x2b;
    ent->aspect = buf.rom.Aspect;
    ent->flags = 0;
    u8 i;   // (the original reuses one variable here and for the loops below)
    // written this way to match the original: these dead stores are dropped later, but the
    // game's compiler still counted them when it sized its common-subexpression table,
    // which decides the stack slots of the 6 field pointers kept across the calls below
    i = 1; i = 2; i = 3; i = 4; i = 5; i = 6; i = 7; i = 8; i = 9; i = 10; i = 11; i = 12;
    i = buf.rom.trueName;
    if (i) ent->flags = CHAR_TrueName;
    i = buf.rom.Heavy;
    if (i) ent->flags |= CHAR_IsHeavy;
    memcpy(ent->Skills, &buf.rom.Alchemist, sizeof(ent->Skills));
    memcpy(ent->weaponProf, &buf.rom.Bite, sizeof(ent->weaponProf));
    memcpy(ent->stats, &buf.rom.Intelligence, 6);
    memcpy(&ent->morale, &buf.rom.morale, 3);   // morale, level, base damage

    // the rest is read with a cursor `at` through the record's bytes
    u8 at = 79;   // the weapons
    for (i = 0; i < 3; i++, at += 2) ent->weapon[i] = ItemDB_SwapEndian(buf.space + at);
    memcpy(&ent->perception, buf.space + at, 2);
    at += 2;
    for (i = 0; i < 5; i++, at += 2) ent->spells[i] = ItemDB_SwapEndian(buf.space + at);
    ent->School = buf.space[at++];
    memcpy(ent->Spell_levels, buf.space + at, 5);
    at += 5;
    memcpy(ent->unk0x55, buf.space + at, 5);
    at += 5;
    memcpy(ent->unk0x5a, buf.space + at, 4);
    at += 4;
    ent->Armor = ItemDB_SwapEndian(buf.space + at);
    at += 2;
    ent->BaseProtect = buf.space[at++];
    ent->Sheild = ItemDB_SwapEndian(buf.space + at);
    at += 2;
    ent->sheildStat = buf.space[at++];
    for (i = 0; i < 2; i++) {
        ent->Resist[i] = buf.space[at++];
        ent->resistAmmount[i] = buf.space[at++] * 0.25f;   // stored in quarters
    }
    for (i = 0; i < 4; i++, at += 2) ent->ritualIDs[i] = ItemDB_SwapEndian(buf.space + at);
    memcpy(ent->RiualLvs, buf.space + at, 4);
    at += 4;
    ent->EXP = buf.space[at++] * 50;
    ent->loot_Category = buf.space[at++];
    *pos = p + sizeof(Entity_ROM);
}

// Load the whole entity table into RAM, group by group.
void EntityDB::Init() {
    s32 pos = 0;
    load_db_array_size(entityDBROM, &total, (u32*)&pos);
    ALLOCS(entities, total * sizeof(EntityRAM), 1233);
    u8 next = 0;
    for (u8 i = 0; i < ENTITY_GROUPS; i++) {
        load_db_array_size(entityDBROM, catSizes + i, (u32*)&pos);
        unk[i] = next;
        for (u8 j = 0; j < catSizes[i]; j++, next++) Load(next, &pos);
    }
}

// Release the table again.
void EntityDB::Free() {
    HFREE(entities, 1258);
}

// The portrait (Borg8 index) of entity `id`.
u32 EntityDB::GetPortrait(ItemID id) {
    u8 index = GETINDEX(id) + 1;   // the tables count from 1
    switch (ITEMIDTYPE(id)) {
        case DB_ENTITY:
            for (s32 i = 0; gEntityExtras[i].index != 0; i++)
                if (gEntityExtras[i].index == index) return gEntityExtras[i].portrait;
            return BORG8_PortraitNPCMale1;
        case DB_DIALOUGEENTITY:
            for (s32 i = 0; dailougEnt_info_array[i].index != 0; i++)
                if (dailougEnt_info_array[i].index == index) return dailougEnt_info_array[i].portrait;
            return BORG8_PortraitNPCMale1;
    }
    return BORG8_PortraitNPCMale1;
}

// The model (Borg7 index) of entity `id`.
u32 EntityDB::GetBorg7(ItemID id) {
    u8 index = GETINDEX(id) + 1;   // the tables count from 1
    switch (ITEMIDTYPE(id)) {
        case DB_ENTITY:
            for (s32 i = 0; gEntityExtras[i].index != 0; i++)
                if (gEntityExtras[i].index == index) return gEntityExtras[i].Model;
            return BORG7_Bat;
        case DB_DIALOUGEENTITY:
            for (s32 i = 0; dailougEnt_info_array[i].index != 0; i++)
                if (dailougEnt_info_array[i].index == index) return dailougEnt_info_array[i].model;
            return BORG7_Bat;
    }
    return BORG7_Bat;
}

// The name of entity `id` (unused by the game).
char* EntityDB::GetEntityName(ItemID id) {
    u8 index = GETINDEX(id);
    switch (ITEMIDTYPE(id)) {
        case DB_ENTITY: return entities[index].Name;
        case DB_DIALOUGEENTITY: return gDialogEntityDBp->ents[index].name;
        default: CRASH("Invalid ID type in GetEntityName!", FILENAME);
    }
    return NULL;
}

// Collision radius plus a quarter (older builds used it in combat setup).
float GetPaddedRadius(EntityDB* db, ItemID id) {
    return db->GetCollideRadius(id) + .25f;
}

// How far entity `id` sees (for sneaking); almost always 10.
float EntityDB::GetPerception(ItemID id) {
    float value;
    if (ITEMIDTYPE(id) != DB_DIALOUGEENTITY) value = entities[GETINDEX(id)].perception;
    else value = 10.0f;
    return value;
}

// An unknown value of entity `id` (2 for dialogue entities).
float EntityDB::GetVal_21h(ItemID id) {
    float value;
    if (ITEMIDTYPE(id) != DB_DIALOUGEENTITY) value = entities[GETINDEX(id)].unk0x21;
    else value = 2.0f;
    return value;
}

// The height of entity `id` (model height times scale).
float EntityDB::GetHeight(ItemID id) {
    u8 index = GETINDEX(id) + 1;   // the tables count from 1
    switch (ITEMIDTYPE(id)) {
        case DB_ENTITY:
            for (s32 i = 0; gEntityExtras[i].index != 0; i++)
                if (gEntityExtras[i].index == index) return gEntityExtras[i].height * gEntityExtras[i].scale;
            return 1.0f;
        case DB_DIALOUGEENTITY:
            for (s32 i = 0; dailougEnt_info_array[i].index != 0; i++)
                if (dailougEnt_info_array[i].index == index) return dailougEnt_info_array[i].a * dailougEnt_info_array[i].b;
            return 1.0f;
    }
    return 1.0f;
}

// Eye level of entity `id` (for the camera).
float EntityDB::GetHeightMinPoint2(ItemID id) { return GetHeight(id) - .2f; }

// Height plus 0.35 (unused).
float EntityDB::GetHeightplusPoint35(ItemID id) { return GetHeight(id) + .35f; }

// 0x7F for a few monsters that can't fight normally, else 0xFF.
u8 EntityDB::BattleCheck(ItemID id) {
    if (ITEMIDTYPE(id) != DB_DIALOUGEENTITY) {
        s32 index = GETINDEX(id);
        if (index < 0xAF) return 0xFF;
        if (index < 0xB6 || index == 0xC0) return 0x7F;   // entities 0xAF-0xB5 and 0xC0
        return 0xFF;
    }
    return 0xFF;
}

// Where entity `id`'s attack hits: a fraction (0-1) of its attack animation
// (0.4 if it has none). The actors use it to find the hit frame.
float EntityDB::GetFloatA(ItemID id) {
    if (ITEMIDTYPE(id) == DB_DIALOUGEENTITY) return 0.4f;
    u8 index = GETINDEX(id) + 1;   // the extras table counts from 1
    for (s32 i = 0; gEntityExtras[i].index != 0; i++)
        if (gEntityExtras[i].index == index) return gEntityExtras[i].hitPoint;
    return 0.4f;
}

// The hit point for the other attack animations: always 0.4 (see GetFloatA).
float EntityDB::RetPoint4(ItemID id) {
    if (ITEMIDTYPE(id) != DB_DIALOUGEENTITY) GETINDEX(id);
    return 0.4f;
}

// False for the archers that shoot left-handed.
u8 EntityDB::IsRightHanded(ItemID id) {
    if (ITEMIDTYPE(id) == DB_DIALOUGEENTITY) return true;
    switch (GETINDEX(id)) {
        case EntInd_NightBoss3:
        case EntInd_NightBoss2:
        case EntInd_NightBoss1:
        case EntInd_Woodsman3:
        case EntInd_Woodsman2:
        case EntInd_BanditBoss3:
        case EntInd_BanditBoss2:
        case EntInd_HumanWoodsman:   // (Rev 1 table; the pseudocode had OgreGuard)
        case EntInd_BanditBoss:
        case EntInd_Becan:
        case EntInd_Keelin:
            return false;
    }
    return true;
}

// The collision radius of entity `id`.
float EntityDB::GetCollideRadius(ItemID id) {
    if (ITEMIDTYPE(id) == DB_DIALOUGEENTITY) return 0.55f;
    u8 index = GETINDEX(id) + 1;   // the extras table counts from 1
    for (s32 i = 0; gEntityExtras[i].index != 0; i++)
        if (gEntityExtras[i].index == index) return gEntityExtras[i].radius;
    return 0.75f;
}

// The model scale of entity `id`.
float EntityDB::GetScale(ItemID id) {
    u8 index = GETINDEX(id) + 1;   // the tables count from 1
    switch (ITEMIDTYPE(id)) {
        case DB_ENTITY:
            for (s32 i = 0; gEntityExtras[i].index != 0; i++)
                if (gEntityExtras[i].index == index) return gEntityExtras[i].scale;
            return 1.0f;
        case DB_DIALOUGEENTITY:
            for (s32 i = 0; dailougEnt_info_array[i].index != 0; i++)
                if (dailougEnt_info_array[i].index == index) return dailougEnt_info_array[i].b;
            return 1.0f;
    }
    return 1.0f;
}
