// =============================================================================
// Library: the CRC-32 lookup table
//
// Builds the 256-entry table for CRC::CalculateCheckSum32 (polynomial
// 0x04C11DB7, most significant bit first) on the heap, and frees it.
//
// Used by: CRC (other/CRC); the save menus call Init and Free.
//
// ROM: 0xCC840-0xCC960 (Rev 1); yaml name "other/CRCtable"
// =============================================================================
// BUILD: other/CRCtable cc840

#include "globals.h"
#include "engine/heapN64.h"
#include "lib/CRC.h"

#define FILENAME "./src/CRCTable.cpp"

// The table entry for byte value `index`.
u32 CRCTable::addEntry(u32 index) {
    u32 value = index << 24;
    for (u32 i = 0; i < 8; i++) {
        if (value & 0x80000000) value = value << 1 ^ CRC_POLY;
        else value <<= 1;
    }
    return value;
}

// Build the table (once).
void CRCTable::Init() {
    if (gCRCTableP == NULL) {
        ALLOCS(gCRCTableP, CRC_TABLESIZE * sizeof(u32), 79);
        u8 i;
        for (i = 0; i < CRC_TABLESIZE - 1; i++) gCRCTableP[i] = addEntry(i);
        gCRCTableP[i] = addEntry(CRC_TABLESIZE - 1);   // (i is a byte, so the last one is done here)
    }
}

// Free the table.
void CRCTable::Free() {
    FREEPTR(gCRCTableP, 99);
}
