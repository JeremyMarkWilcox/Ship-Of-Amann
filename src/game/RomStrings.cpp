// =============================================================================
// Game data: string tables in the cartridge ("RomString")
//
// Text such as the common strings is stored in the ROM as a compressed,
// encrypted table. RomString::Load copies one table from the cartridge,
// unpacks it (LZO), decrypts every string and returns an array of pointers
// to them. RomString::Free releases the table again.
//
// Table layout after unpacking:
//   u16 count, then `count` strings, each as: u8 length, then `length` bytes
//   (the decrypted text, ending in a 0 byte).
// (The original file name was ./src/romstrings.cpp.)
//
// Used by: common strings, cheat codes, Controller Pak menus and others.
//
// ROM: 0x83F80-0x84150 (Rev 1), 0x84050-0x84220 (v1.0)
// =============================================================================
// BUILD: romstrings 83f80

#include "port/data_patch.h"
#include "globals.h"
#include "game/romstring.h"
#include "lib/decompress.h"
#include "port/rom_records.h"   // PORT: big-endian sizes (A3 D5)

#define FILENAME "./src/romstrings.cpp"

// Load the string table at `romAddr` (`size` bytes, compressed) and return
// its strings.
char** RomString::Load(void* romAddr, size_t size) {
    u16 header[32];   // the first 8 bytes of the table: header[0] = unpacked size
    u16* table;       // the unpacked table
    u8* bytes;        // first the packed table from the ROM, then the walk
                      // through the unpacked strings (one variable in the original)
    u32 count;
    char** strings;

    ROMCOPYS(header, romAddr, 8, 54);
    header[0] = Port_Swap16(header[0]);   // PORT: big-endian in the ROM
    ALLOCS(table, header[0], 60);
    ALLOCS(bytes, size, 63);
    ROMCOPYS(bytes, romAddr, size, 66);
    count = 0;
    decompress_LZ01(bytes + 2, size, (u8*)table, &count);
    HFREE(bytes, 74);

    table[0] = Port_Swap16(table[0]);   // PORT: the string count is big-endian
    bytes = (u8*)(table + 1);  // the first string
    count = table[0];
    ALLOCS(strings, count * sizeof(char*), 85);
    for (u16 i = 0; i < count; i++) {
        u8 length = *bytes;
        strings[i] = (char*)(bytes + 1);
        decrypt_string((char*)(bytes + 1), 0x10, 0x103, length);
        some_string_func(strings[i]);
        bytes += length + 1;
    }
    Port_PatchRomStrings(romAddr, strings, count);   // PORT (U8): fixes to the description texts (port/data_patch.h)
    return strings;
}

// Free a string table returned by Load.
void RomString::Free(char** strings) {
    // the first string starts 3 bytes into the table (after the count and its length byte)
    HFREE(*strings - 3, 121);
    HFREE(strings, 122);
}
