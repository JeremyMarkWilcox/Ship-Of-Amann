// =============================================================================
// Data: the dialogue character database
//
// A table in the cartridge ROM of the characters you can talk to: each entry
// is a name (22 characters) and the character's ID. Init() copies the whole
// table into RAM (gDialogEntityDBp->ents), with a 0 added after each name.
//
// Used by: dialogue (names shown in conversations).
//
// ROM: 0x6C5E0-0x6C7D0 (Rev 1); yaml name "data/DialogEntityDB"
// =============================================================================
// BUILD: data/DialogEntityDB 6c5e0   (yaml file name, ROM start: this file is finished and built into the ROM)

#define FILENAME "../data/dialogEntitydb.cpp"   // for RomCopy's error messages

#include "engine/romcopy.h"
#include "engine/heapN64.h"
#include "data/dialougEnt.h"
#include "lib/stringN64.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const dialouge_entity = ROM_PTR(u8, dialouge_entity_OFFSET);   // the table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

// Read only the table's size and make room for it (unused by the game).
void DialogEntityDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(dialouge_entity, &total, &pos);
    ALLOCS(ents, total * sizeof(DialougEnt_RAM), 46);
}

// Copy entry `index` from the ROM table (at byte offset *pos) into RAM.
void DialogEntityDB::Load(u8 index, u32* pos) {
    union {                       // 64-byte copy buffer, like all ROM record reads
        DialougeEntity_ROM rom;
        u8 space[ROMCOPY_BUFFER];
    } buf;
    DialougEnt_RAM* ent = ents + index;
    u32 p = *pos;
    ROMCOPYS(&buf.rom, dialouge_entity + p, sizeof(DialougeEntity_ROM), 63);
    memcpy(ent->name, &buf.rom, 22);
    ent->name[22] = '\0';
    *pos = p + sizeof(DialougeEntity_ROM);
    ent->ID = buf.rom.ID.id + buf.rom.ID.type * 0x100;
}

// Load the whole dialogue character table into RAM.
void DialogEntityDB::Init() {
    u32 pos = 0;
    load_db_array_size(dialouge_entity, &total, &pos);
    ALLOCS(ents, total * sizeof(DialougEnt_RAM), 143);
    for (u8 i = 0; i < total; i++) Load(i, &pos);
}

// Release the table again.
void DialogEntityDB::Free() {
    HFREE(ents, 159);
}
