// The chest (loot) database.
// Code: src/data/ChestDB.cpp

#pragma once

#include "gameclasses/itemID.h"
#include "borg/n64Borg.h"

struct loot_ROM { /* Loot Pools stored in ROM */
    char Name[20];
    ItemID_ROM ID;
    u8 goldLo[2]; /* Endians swapped */
    u8 goldHi[2]; /* Endians swapped */
    u8 armorDrop[2]; /* % armor/Sheild drop */
    u8 WeaponDrop[3]; /* % weapon drop */
    u8 reagentPercent;
    u8 reagentRange[2];
    ItemID_ROM item0;
    u8 item0chance;
    u8 item0quantity[2]; /* lo/hi range */
    ItemID_ROM item1;
    u8 item1chance;
    u8 item1quantity[2];
    ItemID_ROM item3;
    u8 item3chance;
    ItemID_ROM item4;
    u8 item4chance;
    ItemID_ROM item5;
    u8 item5chance;
    ItemID_ROM item6;
    u8 item6chance;
};

struct Loot_RAM { /* Chestdb loaded into RAM */
    char Name[21];
    char unk0x15;
    ItemID ID;
    u16 GoldLo;
    u16 GoldHi;
    u8 armorDrop;
    u8 sheildDrop;
    u8 weaponDrop[3];
    u8 reagentchance;
    u8 reagentLlo;
    u8 reagentHi;
    ItemID itemDrops[6];
    u8 itemDropChances[6];
    u8 itemLo[2];
    u8 itemHi[2];
};

class ChestDB {
    public:
    u8 total;
    Loot_RAM *lootCat;
    void Orphaned();
    void Load(u8 index, u32 *pos);
    void Orphaned2(u16 id);
    void Init();
    void Free();
};

extern ChestDB* gChestDBp;

extern u8 lootList[];//indecies of loot entries

u8 item_chances(container_Dat *chest,u8 chance,u8 QLo,u8 Qhi,u8 slot,ItemID item,u32 isMulti);
void get_chest_loot(ChestDB *db, container_Dat *chest);

