// Item IDs (type and index) and the element and aspect enums.
// Code: src/data/Ids.cpp, src/data/DataGlobals.cpp

#pragma once

#include "typedefs.h"
#include "gameclasses/itemIDList.h"

typedef u16 ItemID;
extern ItemID itemID_array[];
//ItemID endian swapped
// An item ID as stored in the ROM tables: low byte first (LE).
// (Was a union with a u16 "s" view; GCC 2.95 can't reach the fields of an
// anonymous struct, so it is a plain struct now.)
typedef struct{
    u8 id;
    u8 type; // from DB_TYPE
}ItemID_ROM;

struct ArrayHeader { /* ROM Db array Header */
    u8 Size; /* number of items in array */
    u8 unk[3]; //junk bytes
};

// Read the header of a table in the cartridge ROM (src/data/DataGlobals.cpp):
// table = the table's ROM address, *pos = byte offset in it (moved past the header).
void load_db_array_size(void* table, u8* count, u32* pos);

typedef enum ElementEnum {
	ELEMENT_NONE, ELEMENT_EARTH, ELEMENT_SOLAR, ELEMENT_PHYSICAL, ELEMENT_NECROMANCY,
    ELEMENT_FIRE, ELEMENT_LUNAR, ELEMENT_NAMING, ELEMENT_WATER, ELEMENT_MAGIC,
    ELEMENT_AIR, ELEMENT_STAR, ELEMENT_ELEMENTAL, ELEMENT_CHAOS, ELEMENT_CUTTING, 
    ELEMENT_SMASHING, ELEMENT_HOLY
} ElementEnum;

typedef enum AspectEnum {
    ASPECT_NONE,
    ASPECT_LUNAR,
    ASPECT_SOLAR
} AspectEnum;



u8 ItemIsMap(ItemID id);
int getIDIndex_sub(u8* list, u32 total, u8 id);
u8 GetIDIndex(ItemID x,char* file, u32 line);
u16 search_item_array(ItemID id);
ItemID FindItemIDByIndex(u8 index);
s32 Weapon_borg5_lookup(u8 index);   // these return -1 for "no model"
s32 GetWeaponBorg5(ItemID id);
s32 GetArmorBorg5(ItemID id);
s32 ItemBorg5Search(ItemID id);
s32 get_item_borg5(ItemID id);

extern u8 weapons_with_borg5[];

//a leftover from older builds - two of the args were filename and line called.
//both were 0 by the final debug build. 
#define GETINDEX(x) GetIDIndex(x,NULL,0)