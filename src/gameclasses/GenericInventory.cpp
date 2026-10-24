// =============================================================================
// Game classes: the general item list (GenericInventory)
//
// IInventory is the interface every item list has (party inventory, shops,
// chests, loot). GenericInventory is the simple one: 64 slots, each an item
// with a quantity (at most 99). Adding an item that is already there raises
// its quantity; the Cyclops club is never added, and the unused Aspect potion
// becomes a Healing potion. HasNoKeyItem checks for the story's key items.
// (The original file name was ../gameclasses/genericinventory.cpp.)
//
// Used by: shops, chests and loot (the menus that list items), the party.
//
// ROM: 0x738E0-0x73DD0 (Rev 1); yaml name "gameclasses/genericInventory"
// BUILD: gameclasses/genericInventory 738e0
// =============================================================================

#include "globals.h"
#include "gameclasses/GenericInventory.h"
#include "data/weapondb.h"

// The story's key items (letters, the dragon pieces, keys), in the data block.
ItemID key_item_ids[21];  // PORT: was extern (N64 data block). initial values from ROM 0xE3920, filled at start-up (port/data_image.h)

// Is item `id` in the list?
u32 IInventory::HasItem(ItemID id) { return GetItemIndex(id) != -1; }

// Is none of the key items in the list?
u32 IInventory::HasNoKeyItem() {
    for (u32 i = 0; i < ARRAY_COUNT(key_item_ids); i++) {
        if (GetItemIndex(key_item_ids[i]) != -1) return false;
    }
    return true;
}

// The base class's destructor has nothing to do (its copy for the vtable
// comes out at the end of the file).
inline IInventory::~IInventory() {}

// Make an empty list.
GenericInventory::GenericInventory() { Reset(); }

// Free the list's items.
GenericInventory::~GenericInventory() { Clear(); }

// Empty all slots (without freeing anything).
void GenericInventory::Reset() {
    CLEAR(&inv_slots);
    quantity = 0;
}

// Empty all slots and free their items' stat and spell parts.
void GenericInventory::Clear() {
    for (u32 i = 0; i < GEN_CAPACITY; i++) {
        if (inv_slots[i].Quantity) {
            inv_slots[i].Quantity = 0;
            if (inv_slots[i].base.id) inv_slots[i].base.RemoveStatSpell();
        }
    }
    quantity = 0;
}

// (This list isn't loaded.)
void GenericInventory::Load(SaveFile*) {}

// (This list isn't saved.)
void GenericInventory::Save(SaveFile*) {}

// Add `q` of item `id`; false if the list is full (or it's the Cyclops club).
s32 GenericInventory::AddItem(ItemID id, s32 q) {
    ItemID aspect = Potion_Aspect;   // the unused Aspect potion becomes a Healing potion
    if (IDWeapon(weaponList[WeaponInd_CyclopsClub]) == id) return false;
    if (id == aspect) id = Potion_Healing;
    s32 index = GetItemIndex(id);
    if (index != -1) {
        IncItemQuantity(index, q);
        return true;
    }
    for (u32 i = 0; i < GEN_CAPACITY; i++) {
        if (inv_slots[i].Quantity == 0) {
            inv_slots[i].base.InitItem(id);
            inv_slots[i].Quantity = q;
            quantity++;
            return true;
        }
    }
    return false;
}

// Take `q` of item `id` away; false if it isn't there.
s32 GenericInventory::TakeItem(ItemID id, s32 q) {
    s32 index = GetItemIndex(id);
    if (index == -1) return false;
    IncItemQuantity(index, -q);
    return true;
}

// How many slots are used.
s32 GenericInventory::GetQuantity() { return quantity; }

// How many slots there are.
s32 GenericInventory::GetMaxQuantity() { return GEN_CAPACITY; }

// The slot of item `id`, or -1.
s32 GenericInventory::GetItemIndex(ItemID id) {
    for (u32 i = 0; i < GEN_CAPACITY; i++) {
        if (inv_slots[i].Quantity && inv_slots[i].base.id == id) return i;
    }
    return -1;
}

// Slot `index`, or NULL if it is empty (or -1).
Inventory_item* GenericInventory::GetItemEntry(s32 index) {
    if (index == -1) return NULL;
    Inventory_item* entry = &inv_slots[index];
    if (entry->Quantity <= 0) return NULL;
    return entry;
}

// Change the quantity in slot `slot` by `q` (at most 99; at 0 the slot is
// emptied). Returns the new quantity.
s32 GenericInventory::IncItemQuantity(s32 slot, s32 q) {
    if (slot == -1) return 0;
    Inventory_item* entry = &inv_slots[slot];
    if (entry->Quantity <= 0) return 0;
    s32 newQuantity = entry->Quantity + q;
    entry->Quantity = newQuantity;
    if (newQuantity >= 99) {
        entry->Quantity = 99;
        return 99;
    }
    if (newQuantity <= 0) {
        entry->Quantity = 0;
        if (entry->base.id) entry->base.RemoveStatSpell();
        quantity--;
    }
    return entry->Quantity;
}

// The quantity in slot `index` (0 for -1).
u32 GenericInventory::GetItemQuantity(s32 index) {
    if (index == -1) return 0;
    return inv_slots[index].Quantity;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/gameclasses_GenericInventory.inc"
