// =============================================================================
// Save system: stored party members ("SaveEntity", yaml: partyMemberArray)
//
// The game keeps a copy of characters who are not in the active party, so
// they come back with their experience, stats, skills, gear and spells when
// they rejoin. gSaveEntity has 9 slots: 0-3 mirror the party's four places,
// 4-8 are fixed slots for Abrecan, Arturo, Becan, Godric and Keelin.
// Copying a character makes new item and spell instances (deep copy).
// (The debug build also calls an empty SaveEntity::IDK_NOOP() at the start of
// several functions; the retail game doesn't have it.)
// (The original file name was ./src/saveEntity.cpp.)
//
// Used by: the party code, save/load of the game, dialogue (add/remove member).
//
// ROM: 0x187B0-0x19130 (Rev 1); yaml name "partyMemberArray"
// BUILD: partyMemberArray 187b0
// =============================================================================

#include "globals.h"
#include "save/SaveEntity.h"

#define FILENAME "./src/saveEntity.cpp"

// Make the (empty) table of stored characters.
void SaveEntity::Init(void) {
    ALLOCS(gSaveEntity, sizeof(CharSheet*) * SAVEENTSIZE, 81);
    N64memset(gSaveEntity, 0, sizeof(CharSheet*) * SAVEENTSIZE);
}

// Free every stored character and the table.
void SaveEntity::Free(void) {
    for (u8 i = 0; i < SAVEENTSIZE; i++) {
        if (gSaveEntity[i]) {
            Entity::Free(gSaveEntity[i]);
            FREE(gSaveEntity[i], 111);
        }
    }
    FREE(gSaveEntity, 116);
}

// Store copies of the four party members (slots 0-3); empty places free their slot.
void SaveEntity::BenchParty(Party* party) {
    for (u8 i = 0; i < 4; i++) {
        CharSheet* member = party->Members[i];
        if (member == NULL) {
            CharSheet* stored = gSaveEntity[i];
            if (stored) {
                Entity::Free(stored);
                HFREE(stored, 160);   // PORT (K11c, B24): the sheet itself too (the ROM freed only its contents: one leaked per member who left)
                gSaveEntity[i] = NULL;
            }
        } else {
            CharSheet* stored = gSaveEntity[i];
            if (stored == NULL) {
                gSaveEntity[i] = InitEntity(member->ID);
            } else if (stored->ID != member->ID) {
                Entity::Free(stored);
                Entity::Init(gSaveEntity[i], member->ID, 3);
            }
            Copy(member, gSaveEntity[i]);
            BenchInSlot(member);
        }
    }
}

// Return the character stored in slot `slot`.
CharSheet* SaveEntity::GetMember(u16 slot) {
    return gSaveEntity[slot];
}

// Free the character stored in slot `slot` (if any).
void SaveEntity::EraseEntry(u16 slot) {
    if (gSaveEntity[slot]) {
        Entity::Free(gSaveEntity[slot]);
        FREE(gSaveEntity[slot], 205);
    }
}

// Put `member` into slot `slot`, freeing what was there.
void SaveEntity::LoadMember(CharSheet* member, u16 slot) {
    EraseEntry(slot);
    gSaveEntity[slot] = member;
}

// Free every stored character with this ID.
void SaveEntity::EraseEntityOfID(ItemID id) {
    for (u32 i = 0; i < SAVEENTSIZE; i++) {
        if (gSaveEntity[i] && gSaveEntity[i]->ID == id) {
            EraseEntry(i);
        }
    }
}

// Copy the stored version of `member` (from its fixed slot) back into it.
void SaveEntity::CopyMember(CharSheet* member) {
    u8 slot = GetSlot(member->ID);
    if (slot && gSaveEntity[slot]) {
        Copy(gSaveEntity[slot], member);
    }
}

// Make a new character with this ID.
CharSheet* SaveEntity::InitEntity(ItemID id) {
    CharSheet* character;
    ALLOC(character, 294);
    Entity::Init(character, id, 3);
    return character;
}

// Copy armor piece `slot` from `from` to `to` (as a new instance).
void SaveEntity::TransferArmor(CharSheet* from, CharSheet* to, u8 slot) {
    ArmorInstance* source = from->armor[slot];
    ArmorInstance* piece = to->armor[slot];   // the old piece, then the new copy (one variable, as in the ROM)
    if (piece) {
        ArmorInstance_ClearEffect(piece);
        HFREE(piece, 316);
        to->armor[slot] = NULL;
    }
    if (source) {
        ALLOC(piece, 324);
        to->armor[slot] = piece;
        make_temp_armor_3(piece, source->base.id);
        if (piece->base.statMod && source->base.statMod) {   // PORT (K11c): the source's checked too
            piece->base.statMod->mod = source->base.statMod->mod;
        }
        if (piece->base.spellCharge && source->base.spellCharge) {   // PORT (K11c): the source's checked too
            piece->base.spellCharge->Charges = source->base.spellCharge->Charges;
        }
    }
}

// Copy the weapon from `from` to `to` (as a new instance).
void SaveEntity::TransferWeapons(CharSheet* from, CharSheet* to) {
    WeaponInstance* old = to->weapons;
    WeaponInstance* source = from->weapons;
    if (old) {
        passto_clear_weapon_effects(old);
        HFREE(old, 352);
        to->weapons = NULL;
    }
    if (source) {
        WeaponInstance* copy;
        ALLOC(copy, 360);
        to->weapons = copy;
        createTempWeapon(copy, source->base.id);
        if (copy->base.statMod && source->base.statMod) {   // PORT (K11c): the source's checked too
            copy->base.statMod->mod = source->base.statMod->mod;
        }
        if (copy->base.spellCharge && source->base.spellCharge) {   // PORT (K11c): the source's checked too
            copy->base.spellCharge->Charges = source->base.spellCharge->Charges;
        }
    }
}

// Copy inventory item `slot` from `from` to `to` (as a new instance).
void SaveEntity::TransferGear(CharSheet* from, CharSheet* to, u8 slot) {
    CharGear* gear = to->pItemList;
    WeaponInstance* old = (WeaponInstance*)gear->pItem[slot];
    GearInstance* source = from->pItemList->pItem[slot];
    GearInstance* item = gear->pItem[slot];   // the old item, then the new copy (one variable, as in the ROM)
    if (item) {
        clear_weapon_effects((WeaponInstance*)item);
        HFREE(old, 389);
        gear->pItem[slot] = NULL;
        gear->usedItems--;
    }
    if (source) {
        ALLOC(item, 400);
        gear->pItem[slot] = item;
        make_temp_item(item, source->base.id);
        if (item->base.statMod && source->base.statMod) {   // PORT (K11c): the source's checked too
            item->base.statMod->mod = source->base.statMod->mod;
        }
        if (item->base.spellCharge && source->base.spellCharge) {   // PORT (K11c): the source's checked too
            item->base.spellCharge->Charges = source->base.spellCharge->Charges;
        }
        gear->usedItems++;
    }
}

// Copy the spell book from `from` to `to` (new book, new spell instances).
void SaveEntity::TransferSpells(CharSheet* from, CharSheet* to) {
    SpellBook* source = from->spellbook;
    if (source) {
        SpellBook* book = to->spellbook;
        if (book) {
            book->Clear();
            HFREE(book, 435);
            to->spellbook = NULL;
        }
        ALLOC(book, 440);
        to->spellbook = book;
        book->Reset(source->count);
        for (u8 i = 0; i < source->count; i++) {
            SpellInstance* spell = source->spells[i];
            if (spell != NULL) {
                SpellInstance* copy;
                ALLOC(copy, 452);
                book->spells[i] = copy;
                TempSpell::Init(copy, spell->base.id, spell->level);
            }
        }
        book->count = source->count;
    }
}

// Copy a whole character (experience, stats, skills, gear, spells, name).
char* SaveEntity::Copy(CharSheet* from, CharSheet* to) {
    u8 i;
    to->EXP->total = from->EXP->total;
    to->EXP->spending = from->EXP->spending;
    CharStats::Copy(to->Stats, from->Stats);
    to->Skills->Copy(from->Skills);
    for (i = 0; i < 2; i++) TransferArmor(from, to, i);
    TransferWeapons(from, to);
    for (i = 0; i < 12; i++) TransferGear(from, to, i);
    TransferSpells(from, to);
    return N64strcpy(to->name, from->name);
}

// Store a copy of `member` in its fixed slot (only the five characters that have one).
void SaveEntity::BenchInSlot(CharSheet* member) {
    ItemID id = member->ID;
    u8 slot = GetSlot(id);
    if (slot) {
        if (!gSaveEntity[slot]) gSaveEntity[slot] = InitEntity(id);
        Copy(member, gSaveEntity[slot]);
    }
}

// Return the fixed slot (4-8) of a character, or 0 if it has none.
s32 SaveEntity::GetSlot(ItemID id) {
    u8 slot;
    switch (GETINDEX(id)) {
        case EntInd_Abrecan:
            slot = 4;
            break;
        case EntInd_Arturo:
            slot = 5;
            break;
        case EntInd_Becan:
            slot = 6;
            break;
        case EntInd_Godric:
            slot = 7;
            break;
        case EntInd_Keelin:
            slot = 8;
            break;
        default:
            slot = 0;
    }
    return slot;
}
