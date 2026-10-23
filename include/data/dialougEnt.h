// The dialogue entity database (characters you can talk to).
// Code: src/data/DialogEntityDB.cpp

#pragma once

#include "gameclasses/itemID.h"

struct DialougeEntity_ROM { /* Dialouge entity in ROM */
    char name[22];
    ItemID_ROM ID;
};
struct DialougEnt_RAM {
    ItemID ID;
    char name[23];
    u8 b;
};

class DialogEntityDB {
    public:
    u8 total;
    DialougEnt_RAM *ents;
    void Orphaned();
    void Load(u8 index, u32* pos);
    void Init();
    void Free();
};
struct dialougeEntity_Info { /* extended data of Dialouge entities in RAM */
    u16 index;
    u32 model;
    u32 portrait;
    float a;
    float b;
};
extern DialogEntityDB* gDialogEntityDBp;
extern dialougeEntity_Info dailougEnt_info_array[];
extern u8 DialougEntList[];