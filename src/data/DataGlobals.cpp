// =============================================================================
// Data: shared helper for the game's databases
//
// Every database (dialogue characters, items, spells, ...) is a table in the
// cartridge ROM that starts with a small header: the number of entries, then
// 3 unused bytes. Each database's Init() reads that header first with this
// function, then the entries one by one.
//
// Used by: data/DialogEntityDB, data/EntityDB, data/ItemDB and the other DBs.
//
// ROM: 0x6C570-0x6C5E0 (Rev 1); yaml name "data/dataglobals"
// =============================================================================
// BUILD: data/dataglobals 6c570   (yaml file name, ROM start: this file is finished and built into the ROM)

#define FILENAME "../data/dataGlobals.cpp"   // for RomCopy's error messages

#include "engine/romcopy.h"
#include "gameclasses/itemID.h"

// Read the header of the table at `table` (a ROM address), at byte offset *pos.
// Stores the number of entries in *count and moves *pos past the header.
// Returns RomCopy's result.
void load_db_array_size(void* table, u8* count, u32* pos) {
    union {                       // the game copies ROM records into a 64-byte
        ArrayHeader header;       // stack buffer (seen in the ROM's stack frames)
        u8 space[ROMCOPY_BUFFER];
    } buf;
    u32 p = *pos;
    ROMCOPYS(&buf.header, (u8*)table + p, sizeof(ArrayHeader), 0x24);
    *count = buf.header.Size;
    *pos = p + sizeof(ArrayHeader);
}
