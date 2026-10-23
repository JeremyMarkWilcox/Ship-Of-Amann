// The inventory interface every item list follows.
// Code: src/gameclasses/GenericInventory.cpp

#pragma once

#include "save/saveParty.h"
#include "gameclasses/itemInstances.h"

struct Inventory_item {
    ItemInstance base;
    s32 Quantity;
};

//base "interface" for inventory system (pure virtual: its vtable has __pure_virtual)
class IInventory{
    public:
    virtual ~IInventory();
    virtual void Reset() = 0;
    virtual void Clear() = 0;
    virtual void Load(SaveFile*) = 0;
    virtual void Save(SaveFile*) = 0;
    virtual s32 AddItem(ItemID id, s32 quantity) = 0;
    virtual s32 TakeItem(ItemID id, s32 quantity) = 0;
    virtual s32 GetQuantity() = 0; //returns the current ammount of occupied slots
    virtual s32 GetMaxQuantity() = 0; //returns the constant that determines the item array size.
    virtual s32 GetItemIndex(ItemID id) = 0; //returns index of item of id, or -1 if unavailable.
    virtual Inventory_item * GetItemEntry(s32 index) = 0;
    virtual s32 IncItemQuantity(s32 index, s32 ammount) = 0;
    virtual u32 GetItemQuantity(s32 index) = 0; // u32: callers compare it unsigned (sltu, sltiu 99)
    u32 HasItem(ItemID x);
    u32 HasNoKeyItem();
};

