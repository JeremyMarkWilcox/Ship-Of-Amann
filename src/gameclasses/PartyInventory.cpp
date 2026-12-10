// =============================================================================
// Game classes: the party's inventory (PartyInventory)
//
// The party's items: 252 slots. Slots 0-127 hold ordinary items, 128-207 the
// 80 stackable items (herbs, scrolls, potions) each in its own fixed slot,
// 208-238 the 31 key items (letters, maps, keys; an event flag remembers each
// one), and 239-251 the 13 special pieces of equipment (the dragon armor and
// so on). The save file keeps the first 128 slots item by item, the 80
// quantities, and the special equipment; key items come back from their
// event flags. Unused Aspect potions become Healing potions.
// (The original file name was ../gameclasses/inventory.cpp.)
//
// Used by: the party (PARTY->Inventory), shops, menus, save games.
//
// ROM: 0x73DD0-0x749E0 (Rev 1); yaml name "gameclasses/inventory"
// BUILD: gameclasses/inventory 73dd0
//
// All 30 functions match in C++.
// =============================================================================

#include "globals.h"
#include "gameclasses/PartyInventory.h"
#include "game/eventFlag.h"

#define STACKED_COUNT 80    // how many stackable items there are
#define SLOT_STACKED 0x80   // first slot of the 80 stackable items
#define SLOT_KEY 0xD0       // first slot of the key items
#define SLOT_SPECIAL 239    // first slot of the special equipment

// The fixed-slot item lists (in the data block).
ItemID D_800F1890[STACKED_COUNT];   // the 80 stackable items (slots 128-207)  // PORT: was extern (N64 data block). no Rev 1 address known; zero assumed (bss), check in A3
ItemID key_item_array_2[31];   // the 31 key items (slots 208-238)  // PORT: was extern (N64 data block). initial values from ROM 0xE3A30, filled at start-up (port/data_image.h)
u16 key_item_flags_1[31];   // "has key item" event flags  // PORT: was extern (N64 data block). initial values from ROM 0xE39F0, filled at start-up (port/data_image.h)
u16 key_item_flags_2[31];   // map items: the map region they reveal (0: none)  // PORT: was extern (N64 data block). initial values from ROM 0xE3A70, filled at start-up (port/data_image.h)
ItemID D_800F19F0[13];   // the 13 special pieces of equipment (slots 239-251)  // PORT: was extern (N64 data block). no Rev 1 address known; zero assumed (bss), check in A3

// The base class's destructor has nothing to do (its copy for the vtable
// comes out at the end of the file).
inline IInventory::~IInventory() {}

// Make an empty inventory.
PartyInventory::PartyInventory() { Reset(); }

// Free the inventory's items.
PartyInventory::~PartyInventory() { Clear(); }

// Empty all slots (without freeing anything).
void PartyInventory::Reset() {
    CLEAR(&inv_slots);
    quantity = 0;
}

// Empty all slots and free their items' stat and spell parts.
void PartyInventory::Clear() {
    for (u32 i = 0; i < PARTY_CAPACITY; i++) {
        if (inv_slots[i].Quantity) {
            inv_slots[i].Quantity = 0;
            if (inv_slots[i].base.id) inv_slots[i].base.RemoveStatSpell();
        }
    }
    Reset();
}

// Read the inventory from save file `sav`.
void PartyInventory::Load(SaveFile* sav) {
    Clear();
    u32 i;
    Inventory_item* item;
    for (i = 0, item = inv_slots; i < 128; item++, i++) {
        item->Quantity = SaveParty::LoadBits(sav, 8);
        if (item->Quantity == 0) SaveParty::LoadItem(sav, NULL);
        else {
            SaveParty::LoadItem(sav, &item->base);
            quantity++;
        }
    }
    Load80Items(sav);
    LoadKeyItems(sav);
    LoadLast15Items(sav);
    ChangeAspectPotions();
}

// Write the inventory to save file `sav`.
void PartyInventory::Save(SaveFile* sav) {
    u32 i;
    Inventory_item* item;
    for (i = 0, item = inv_slots; i < 128; item++, i++) {
        SaveParty::SaveBits(sav, item->Quantity, 8);
        if (item->Quantity == 0) SaveParty::SaveItem(sav, NULL);
        else SaveParty::SaveItem(sav, &item->base);
    }
    Save80(sav);
    SaveNoop(sav);
    Save239(sav);
}

// Add `q` of item `id` (in its fixed slot if it has one); false if full.
s32 PartyInventory::AddItem(ItemID id, s32 q) {
    if (id == Potion_Aspect) id = Potion_Healing;   // the unused Aspect potion
    s32 index = GetItemIndex(id);
    if (index != -1) {
        // PORT (K10a): a new item joins a stack still as new (a fresh wand never merges into a used one)
        if (index < 128 && (inv_slots[index].base.spellCharge || inv_slots[index].base.statMod)) {
            ItemInstance fresh;
            fresh.InitItem(id);
            s32 charges = fresh.spellCharge ? fresh.spellCharge->Charges : -1;
            s32 same = FindStack(id, charges, fresh.statMod);
            fresh.RemoveStatSpell();
            if (same == -1) {
                s32 slot = FreeGeneralSlot();
                if (slot == -1) return false;
                AddNewItem(slot, id, q);
                return true;
            }
            index = same;
        }
        IncItemQuantity(index, q);
        return true;
    }
    if (AddKeyItem(id, q)) return true;
    if (AddKeyItem2(id, q)) return true;
    if (AddKeyEquipment(id, q)) return true;
    for (u32 slot = 0; slot < 128; slot++) {
        if (!inv_slots[slot].Quantity) {
            AddNewItem(slot, id, q);
            return true;
        }
    }
    return false;
}

// PORT (K10a): is the stat change the same (both none, or the same stat and amount)?
static bool SameMod(const StatMod* a, const StatMod* b) {
    if (!a || !b) return a == b;
    return a->stat == b->stat && a->mod == b->mod;
}

// PORT (K10a): the first stack of `id` with these charges (-1: any) and this stat change, or -1.
s32 PartyInventory::FindStack(ItemID id, s32 charges, const StatMod* mod) {
    for (u32 i = 0; i < PARTY_CAPACITY; i++) {
        Inventory_item* e = &inv_slots[i];
        if (!e->Quantity || e->base.id != id) continue;
        if (charges != -1 && e->base.spellCharge && e->base.spellCharge->Charges != charges) continue;
        if (!SameMod(e->base.statMod, mod)) continue;
        return i;
    }
    return -1;
}

// PORT (U107, S5-B1): see PartyInventory.h (AddItem's own rule: a stack as new among one ID's stacks)
s32 PartyInventory::SlotAsNew(ItemID id) {
    s32 index = GetItemIndex(id);
    if (index == -1 || index >= 128 || !(inv_slots[index].base.spellCharge || inv_slots[index].base.statMod)) return index;
    ItemInstance fresh;
    fresh.InitItem(id);
    s32 charges = fresh.spellCharge ? fresh.spellCharge->Charges : -1;
    s32 same = FindStack(id, charges, fresh.statMod);
    fresh.RemoveStatSpell();
    return same != -1 ? same : index;
}

// PORT (K10a): an empty slot among the first 128 (the general ones), or -1.
s32 PartyInventory::FreeGeneralSlot() {
    for (u32 i = 0; i < 128; i++)
        if (!inv_slots[i].Quantity) return i;
    return -1;
}

// PORT (K10a): put one item back with its own charges and stat change (see PartyInventory.h).
s32 PartyInventory::AddItemKeeping(ItemID id, s32 charges, StatMod* mod) {
    s32 slot = FindStack(id, charges, mod);
    if (slot != -1) {
        IncItemQuantity(slot, 1);
        if (mod) HFREE(mod, __LINE__);
        return slot;
    }
    s32 existing = GetItemIndex(id);
    if (existing == -1 || existing >= 128) {
        // none yet (or a special slot): the game's own way, then the item's values on the stack
        if (!AddItem(id, 1)) {
            if (mod) HFREE(mod, __LINE__);
            return -1;
        }
        slot = existing != -1 ? existing : GetItemIndex(id);
    } else {
        slot = FreeGeneralSlot();
        if (slot == -1) {
            if (mod) HFREE(mod, __LINE__);
            return -1;
        }
        AddNewItem(slot, id, 1);
    }
    Inventory_item* e = &inv_slots[slot];
    if (e->base.statMod) HFREE(e->base.statMod, __LINE__);
    e->base.statMod = mod;
    if (charges != -1 && e->base.spellCharge) e->base.spellCharge->Charges = (u8)charges;
    return slot;
}

// PORT (K10a): take one item: from the slot holding `item`, else a stack like it, else the first of its ID.
s32 PartyInventory::TakeItemAt(ItemInstance* item) {
    for (u32 i = 0; i < PARTY_CAPACITY; i++)
        if (&inv_slots[i].base == item && inv_slots[i].Quantity > 0) {
            IncItemQuantity(i, -1);
            return true;
        }
    s32 slot = FindStack(item->id, item->spellCharge ? item->spellCharge->Charges : -1, item->statMod);
    if (slot != -1) {
        IncItemQuantity(slot, -1);
        return true;
    }
    return TakeItem(item->id, 1);
}

// Take `q` of item `id` away; false if it isn't there.
s32 PartyInventory::TakeItem(ItemID id, s32 q) {
    s32 index = GetItemIndex(id);
    if (index == -1) return false;
    IncItemQuantity(index, -q);
    return true;
}

// How many slots are used.
s32 PartyInventory::GetQuantity() { return quantity; }

// How many slots there are.
s32 PartyInventory::GetMaxQuantity() { return PARTY_CAPACITY; }

// The slot of item `id`, or -1.
s32 PartyInventory::GetItemIndex(ItemID id) {
    for (u32 i = 0; i < PARTY_CAPACITY; i++) {
        if (inv_slots[i].Quantity && inv_slots[i].base.id == id) return i;
    }
    return -1;
}

// Slot `slot`, or NULL if it is empty (or -1).
Inventory_item* PartyInventory::GetItemEntry(s32 slot) {
    if (slot == -1) return NULL;
    Inventory_item* entry = &inv_slots[slot];
    if (entry->Quantity <= 0) return NULL;
    return entry;
}

// Change the quantity in slot `slot` by `q` (at most 99; at 0 the slot is
// emptied and a key item's flag cleared). Returns the new quantity.
s32 PartyInventory::IncItemQuantity(s32 slot, s32 q) {
    if (slot == -1) return 0;
    Inventory_item* item = &inv_slots[slot];
    if (item->Quantity <= 0) return 0;
    s32 newQuantity = item->Quantity + q;
    item->Quantity = newQuantity;
    if (newQuantity >= 99) {
        item->Quantity = 99;
        return 99;
    }
    if (newQuantity <= 0) {
        ItemID id = item->base.id;
        search_from_80_items(id, slot);
        key_item_flags(id, slot);   // clears a key item's flag
        Item_is_in_some_array(id, slot);
        item->Quantity = 0;
        if (id) item->base.RemoveStatSpell();
        quantity--;
    }
    return item->Quantity;
}

// The quantity in slot `slot` (0 for -1).
u32 PartyInventory::GetItemQuantity(s32 slot) {
    if (slot == -1) return 0;
    return inv_slots[slot].Quantity;
}

// Put a stackable item in its fixed slot; false if it isn't one.
s32 PartyInventory::AddKeyItem(ItemID id, s32 q) {
    s32 slot = SearchArray(D_800F1890, ARRAY_COUNT(D_800F1890), id);
    if (slot == -1) return false;
    AddNewItem(slot + SLOT_STACKED, id, q);
    return true;
}

// Put a key item in its fixed slot and set its flags; false if it isn't one.
s32 PartyInventory::AddKeyItem2(ItemID id, s32 q) {
    s32 slot = SearchArray(key_item_array_2, ARRAY_COUNT(key_item_array_2), id);
    if (slot == -1) return false;
    setEventFlag(key_item_flags_2[slot], true);
    AddNewItem(slot + SLOT_KEY, id, q);
    setEventFlag(key_item_flags_1[slot], true);
    return true;
}

// Put a special piece of equipment in its fixed slot; false if it isn't one.
s32 PartyInventory::AddKeyEquipment(ItemID id, s32 q) {
    s32 slot = SearchArray(D_800F19F0, ARRAY_COUNT(D_800F19F0), id);
    if (slot == -1) return false;
    AddNewItem(slot + SLOT_SPECIAL, id, q);
    return true;
}

// Is `id` one of the stackable items?
s32 PartyInventory::search_from_80_items(ItemID id, s32) {
    s32 slot = SearchArray(D_800F1890, ARRAY_COUNT(D_800F1890), id);
    return slot != -1;
}

// Is `id` a key item? If so, clear its "has" flag.
s32 PartyInventory::key_item_flags(ItemID id, s32) {
    s32 slot = SearchArray(key_item_array_2, ARRAY_COUNT(key_item_array_2), id);
    if (slot == -1) return false;
    setEventFlag(key_item_flags_1[slot], false);
    return true;
}

// Is `id` one of the special pieces of equipment?
s32 PartyInventory::Item_is_in_some_array(ItemID id, s32) {
    s32 slot = SearchArray(D_800F19F0, ARRAY_COUNT(D_800F19F0), id);
    return slot != -1;
}

// Read the stackable items' quantities.
void PartyInventory::Load80Items(SaveFile* sav) {
    for (u32 i = 0; i < STACKED_COUNT; i++) {
        s32 q = SaveParty::LoadBits(sav, 8);
        if (q) AddNewItem(i + SLOT_STACKED, D_800F1890[i], q);
    }
}

// Give back the key items whose flags are set.
void PartyInventory::LoadKeyItems(SaveFile* sav) {
    for (u32 i = 0; i < 31; i++) {
        if (getEventFlag(key_item_flags_1[i])) AddNewItem(i + SLOT_KEY, key_item_array_2[i], 1);
    }
}

// Read the special pieces of equipment.
void PartyInventory::LoadLast15Items(SaveFile* sav) {
    u32 i = 0;
    u32 oneEach = 1;   // (set up after i = 0, as the ROM does: these slots hold one item each)
    Inventory_item* item;
    for (item = &inv_slots[SLOT_SPECIAL]; i < 13; i++, item++) {
        SaveParty::LoadItem(sav, &item->base);
        if (item->base.id) {
            item->Quantity = oneEach;
            quantity++;
        }
    }
}

// Write the stackable items' quantities.
void PartyInventory::Save80(SaveFile* sav) {
    for (u32 i = 0; i < STACKED_COUNT; i++) SaveParty::SaveBits(sav, inv_slots[i + SLOT_STACKED].Quantity, 8);
}

// (The key items aren't saved: their event flags are.)
void PartyInventory::SaveNoop(SaveFile* sav) {}

// Write the special pieces of equipment.
void PartyInventory::Save239(SaveFile* sav) {
    u32 i;
    Inventory_item* item;
    for (i = 0, item = &inv_slots[SLOT_SPECIAL]; i < 13; item++, i++) {
        if (item->Quantity) SaveParty::SaveItem(sav, &item->base);
        else SaveParty::SaveItem(sav, NULL);
    }
}

// Put `quant` of item `id` in slot `slot`.
void PartyInventory::AddNewItem(int slot, ItemID id, s32 quant) {
    Inventory_item* item = &inv_slots[slot];
    item->base.InitItem(id);
    item->Quantity = quant;
    quantity++;
}

// The index of `query` in `array` (`size` long), or -1.
int PartyInventory::SearchArray(ItemID* array, u32 size, ItemID query) {
    for (u32 i = 0; i < size; i++) {
        if (array[i] == query) return i;
    }
    return -1;
}

// Turn Aspect potions into Healing potions.
void PartyInventory::ChangeAspectPotions() {
    s32 index = GetItemIndex(Potion_Aspect);
    if (index != -1) {
        Inventory_item* item = &inv_slots[index];
        AddItem(Potion_Healing, item->Quantity);
        TakeItem(item->base.id, item->Quantity);
    }
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/gameclasses_PartyInventory.inc"
