// =============================================================================
// Data: the shop database
//
// A table in the cartridge ROM with one record per shop: who runs it and up
// to 23 items in stock. The first 20 items also have three price bytes
// (multi[1] is the price multiplier). Init() copies the whole table into RAM
// (gShopDBP->shops).
//
// Used by: shops and barter menus.
//
// ROM: 0x6DFD0-0x6E280 (Rev 1); yaml name "data/shopdb"
// =============================================================================
// BUILD: data/shopdb 6dfd0

#define FILENAME "../data/shopdb.cpp"   // for RomCopy's error messages

#include "globals.h"
#include "data/shopdb.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "port/rom_offsets.h"   // PORT: ROM positions as offsets

static u8* const shopDBROM = ROM_PTR(u8, shopDBROM_OFFSET);   // the shop table in the cartridge ROM  // PORT: N64 linker symbol for a ROM position; a ROM offset on PC

#define STOCK_SIZE 23
#define PRICED_ITEMS 20   // the first 20 stock items have price bytes

// Read only the table's size and make room for it (unused by the game).
void ShopDB::Orphaned() {
    u32 pos = 0;
    load_db_array_size(shopDBROM, &total, &pos);
    ALLOCS(shops, total * sizeof(shop_ram), 54);
}

// Copy shop `index` from the ROM table (at byte offset *pos) into RAM.
void ShopDB::Load(u8 index, u32* pos) {
    union {                       // 64-byte copy buffers, like all ROM record reads
        shop_ROM rom;
        u8 space[ROMCOPY_BUFFER * 2];
    } buf;
    shop_ram* shop = shops + index;
    u32 p = *pos;
    ROMCOPYS(&buf.rom, shopDBROM + p, sizeof(shop_ROM), 71);
    shop->shopkeep = buf.rom.shopkeep.id + buf.rom.shopkeep.type * 0x100;
    u8 at = 2;   // byte cursor through the record: the stock starts here
    for (u8 i = 0; i < STOCK_SIZE; i++) {
        u8 lo = at++;
        u8 hi = at++;
        shop->stock[i] = (ItemID)(buf.space[lo] + buf.space[hi] * 0x100);
        if (i < PRICED_ITEMS) {
            shop->multi[0][i] = buf.space[at++];
            shop->multi[1][i] = buf.space[at++];
            shop->multi[2][i] = buf.space[at++];
        }
    }
    *pos = p + sizeof(shop_ROM);
}

// Load the whole shop table into RAM.
void ShopDB::Init() {
    u32 pos = 0;
    load_db_array_size(shopDBROM, &total, &pos);
    ALLOCS(shops, total * sizeof(shop_ram), 116);
    for (u8 i = 0; i < total; i++) Load(i, &pos);
}

// Release the table again.
void ShopDB::Free() {
    HFREE(shops, 132);
}
