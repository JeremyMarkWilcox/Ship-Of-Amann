// A general item list (used by shops, chests and the party).
// Code: src/gameclasses/GenericInventory.cpp

#pragma once

#include "gameclasses/IInventory.h"


#define GEN_CAPACITY 64
//Inventory class used by most item sources
class GenericInventory : public IInventory{
    public:
    Inventory_item inv_slots[GEN_CAPACITY];
    s32 quantity;   // s32 like the slots' Quantity (the same alias set)
    GenericInventory(); // a real function in the ROM (0x80072D90), not inlined
    void Reset();
    void Clear();
    void Load(SaveFile*);
    void Save(SaveFile*);
    s32 AddItem(ItemID id, s32 q);
    s32 TakeItem(ItemID id, s32 q);
    s32 GetQuantity();
    s32 GetMaxQuantity();
    s32 GetItemIndex(ItemID id);
    Inventory_item* GetItemEntry(s32);
    s32 IncItemQuantity(s32 index, s32 ammount);
    u32 GetItemQuantity(s32 index);
    ~GenericInventory();
};