// The party's inventory.
// Code: src/gameclasses/PartyInventory.cpp

#pragma once

#include "gameclasses/IInventory.h"

#define PARTY_CAPACITY 252
//Inventory class used by the party.
class PartyInventory : public IInventory{ // not virtual: the ROM passes a PartyInventory* straight on as IInventory* (no base pointer)
    public:
        PartyInventory();
        virtual ~PartyInventory();
        virtual void Reset();
        virtual void Clear();
        virtual void Load(SaveFile*);
        virtual void Save(SaveFile*);
        virtual s32 AddItem(ItemID id, s32 quantity);
        virtual s32 TakeItem(ItemID id, s32 quantity);
        virtual s32 GetQuantity(); //returns the current ammount of occupied slots
        virtual s32 GetMaxQuantity(); //returns the constant that determines the item array size.
        virtual s32 GetItemIndex(ItemID id); //returns index of item of id, or -1 if unavailable.
        virtual Inventory_item* GetItemEntry(s32 index);
        virtual s32 IncItemQuantity(s32 index, s32 ammount);
        virtual u32 GetItemQuantity(s32 index);
        // PORT (K10a): an item with its own charges / stat change keeps them. AddItemKeeping puts one item (charges -1:
        // none; `mod` is taken over, freed if not kept) on a stack with the same charges and stat change, else in a new
        // slot; returns the slot or -1. TakeItemAt takes one from the slot holding `item` (the menu's selection), else
        // from a stack like it, else the first of its ID.
        s32 AddItemKeeping(ItemID id, s32 charges, StatMod* mod);
        s32 TakeItemAt(ItemInstance* item);
        // PORT (U107, sweep 5 S5-B1): the slot an item of `id` as new is in (the stack AddItem puts a purchase on),
        // else the first slot of the ID (-1: none)
        s32 SlotAsNew(ItemID id);
    private:
        s32 FindStack(ItemID id, s32 charges, const StatMod* mod);   // PORT (K10a)
        s32 FreeGeneralSlot();                                     // PORT (K10a): an empty slot of the first 128, or -1
        Inventory_item inv_slots[PARTY_CAPACITY];
        s32 quantity;   // s32 like the slots' Quantity (the same alias set)
        s32 AddKeyItem(ItemID id,s32 q);
        s32 AddKeyItem2(ItemID id,s32 q);
        s32 AddKeyEquipment(ItemID id,s32 q);
        s32 search_from_80_items(ItemID id,s32 slot); // slot unused (the ROM passes it)
        s32 key_item_flags(ItemID id,s32 slot);
        s32 Item_is_in_some_array(ItemID id,s32 slot);
        void Load80Items(SaveFile* sav);
        void LoadKeyItems(SaveFile* sav);
        void LoadLast15Items(SaveFile* sav);
        void Save80(SaveFile* sav);
        void SaveNoop(SaveFile* sav); //save the key items? made redundant by event flag check.
        void Save239(SaveFile* sav);
        void AddNewItem(int slot,ItemID item,s32 quant);
        int SearchArray(ItemID *array,u32 size,ItemID query);
        void ChangeAspectPotions();
};