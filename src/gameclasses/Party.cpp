// =============================================================================
// Game classes: the party (Party)
//
// The party: up to 4 members (character sheets), the party inventory and gold.
// Adds and removes members (with their story event flags), equips and
// unequips items with their stat and skill checks, and does the party's skill
// checks and actions: diplomacy, lore, bartering, camping and ambushes,
// lockpicking and traps, healing with hands or herbs, potion and armor
// crafting, appraising.
// (The original file name was ../gameclasses/party.cpp.)
//
// Used by: the game loop, menus (inventory, equipment, camp, shops, crafting),
// combat, dialogue, save games.
//
// ROM: 0x75210-0x7A8D0 (Rev 1); yaml name "gameclasses/party"
// BUILD: gameclasses/party 75210
//
// All 102 functions match in C++.
// =============================================================================

#define FILENAME "../gameclasses/party.cpp"

#include "globals.h"
#include "save/SaveEntity.h"
#include "data/weapondb.h"
#include "combat/CombatStruct.h"
#include "ui/widgets/textPopup.h"
#include "ui/menus/crafting/potion.h"

#include "data/armordb.h"
#include "data/itemDB.h"
#include "port/enhance.h"   // PORT (B07): the revival
#include "port/port_log.h"
#include "port/battle_info.h"   // PORT (U103): the Stamina costs said

// Is `id` a real item? (The game compares IDs as signed 16-bit numbers with -1.)
#define IS_ID(id) ((s16)(id) != Item_NONE)

// Set a color field by field (the game does it this way, not with a constant copy).
#define SET_RGBA(c, r, g, b, a) ((c).R = (r), (c).G = (g), (c).B = (b), (c).A = (a))
#define SET_COLOR(c, color) SET_RGBA(c, color)

// The full item ID of an entity (the type is added in the high byte).
#define ENTITY_ID(name) (entityList[EntInd_##name] + (DB_ENTITY << 8))
#define WEAPON_ID(name) (weaponList[WeaponInd_##name] + (DB_WEAPON << 8))

// Clear the party and make its inventory.
void Party::Init() {
    CLEAR(this);
    Inventory = new PartyInventory();
}

// Free the inventory and all members.
void Party::Free() {
    if (Inventory) {
        delete Inventory;
        Inventory = NULL;
    }
    for (u16 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            Entity::Free(Members[i]);
            FREE(Members[i], 232);
        }
    }
}

// Set the story flags of party member `id`: with `alive`, its "joined" flag to
// `state` and its "left" flag to the opposite; else its "dead" flag to `state`.
void Party::CheckFlags(ItemID id, bool alive, bool state) {
    u16 i;
    u32 index = GETINDEX(id);
    if (alive) {
        #define MemberStayLeave(n) EntInd_##n, FLAG_Party##n##Join, FLAG_Party##n##Leave
        u16 joinFlags[][3] = {   // entity index, "joined" flag, "left" flag
            {MemberStayLeave(Farris)}, {MemberStayLeave(Abrecan)}, {MemberStayLeave(Arturo)},
            {MemberStayLeave(Baird)}, {MemberStayLeave(Becan)}, {MemberStayLeave(Brenna)},
            {MemberStayLeave(Donovan)}, {MemberStayLeave(Dougal)}, {MemberStayLeave(Godric)},
            {MemberStayLeave(Keelin)}, {MemberStayLeave(Niesen)}, {MemberStayLeave(Rheda)},
            {EntInd_Sholeh, FLAG_PartySholehJoin, FLAG_PartySholehLeaveRev1}, {0xFFFF, 0, 0}};
        STACK_PAD(joinFlags);
        i = 0;
        if (joinFlags[0][0] != 0xFFFF) {
            for (; joinFlags[i][0] != 0xFFFF; i++) {
                if (joinFlags[i][0] == (u16)index) {
                    setEventFlag(joinFlags[i][1], state);
                    setEventFlag(joinFlags[i][2], !state);
                    return;
                }
            }
        }
    } else {
        // The game's compiler never reuses a finished block's stack space, so
        // this table comes after joinFlags' space. Take that space here (unused),
        // or our compiler would put the table there.
        u16 joinFlagsSpace[14][3];
        #define MemberDead(n) EntInd_##n, FLAG_Party##n##Death
        u16 deathFlags[] = {   // entity index, "dead" flag
            MemberDead(Farris), MemberDead(Abrecan), MemberDead(Arturo), MemberDead(Baird),
            MemberDead(Becan), MemberDead(Brenna), MemberDead(Donovan), MemberDead(Dougal),
            MemberDead(Godric), MemberDead(Keelin), MemberDead(Niesen), MemberDead(Rheda),
            MemberDead(Sholeh), 0xFFFF, 0xFFFF};
        STACK_PAD(deathFlags);
        for (u16 j = 0; deathFlags[j] != 0xFFFF; j += 2) {
            if ((u16)index == deathFlags[j]) {
                setEventFlag(deathFlags[j + 1], state);
                break;
            }
        }
    }
}

// Set the death flags of the members that died.
void Party::CheckDeaths() {
    for (u8 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member) CheckFlags(member->ID, false, Entity::isDead(member));
    }
}

// Add character `id` to the party (in the first free slot); false if the party is full or `id` is in it.
u8 Party::AddMember(ItemID id) {
    if (PartySize == MAXPARTY) return false;
    if (GetMemberById(id)) return false;   // PORT (K11f, B25): never twice (a recruit's NPC talked to again added a second copy)
    u8 slot = 0;
    if (Members[0]) {
        do slot++;
        while (slot < MAXPARTY && Members[slot]);
    }
    ALLOCL(Members[slot], 343);
    Entity::Init(Members[slot], id, 0);
    PartySize++;
    CheckFlags(id, true, true);
    SaveEntity::CopyMember(Members[slot]);
    return true;
}

// Is a piece of the member's starting equipment missing? (False if it lacks
// starting armor or a shield; else true when it holds a weapon or never had one.)
u8 Party::isMemberUnequipped(u8 slot) {
    CharSheet* chara = Members[slot];
    EntityRAM* start = &gEntityDB->entities[GETINDEX(chara->ID)];
    if (!chara->armor[0] && IS_ID(start->Armor)) return false;
    if (!chara->armor[1] && IS_ID(start->Sheild)) return false;
    if (chara->weapons == NULL) {
        if (IS_ID(start->weapon[0])) return false;
        if (IS_ID(start->weapon[1])) return false;
        if (IS_ID(start->weapon[2])) return false;
    }
    return true;
}

// The member with ID `id`, or NULL.
CharSheet* Party::GetMemberById(ItemID id) {
    u8 slot;
    return GetMemberById2(id, &slot);
}

// The member with ID `id` (its slot in *oIndex), or NULL.
CharSheet* Party::GetMemberById2(ItemID id, u8* oIndex) {
    *oIndex = GetMemberIndex(id);
    if (*oIndex != 0xFF) return Members[*oIndex];
    return NULL;
}

// Close the gaps in the member list (unused).
void Party::MoveCharSheet() {
    for (u32 i = 0; i < MAXPARTY - 1; i++) {
        if (Members[i] == NULL) {
            u32 j;
            for (j = i; j < MAXPARTY - 1; j++) Members[j] = Members[j + 1];
            Members[j] = NULL;
        }
    }
}

// The slot of the member with ID `id`, or 0xFF.
u8 Party::GetMemberIndex(ItemID id) {
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i] && Members[i]->ID == id) return i;
    }
    return 0xFF;
}

// Let member `id` leave the party (if it is in it).
u8 Party::removeAliveMemberByID(ItemID id) {
    u8 slot = GetMemberIndex(id);
    if (slot == 0xFF) return false;
    return RemoveAliveMember(slot);
}


// Let the member in slot `slot` leave: its equipment goes to the inventory.
u8 Party::RemoveAliveMember(u8 slot) {
    StripMember(slot, 1);
    // PORT (U31, E13): his potions end as he leaves, as if they had run out. The bench copy BenchParty makes takes his
    // stats with a potion's bonus in them but not the potion (SaveEntity::Copy copies no effects), so a Strength or
    // Dexterity Potion's +10 came back with him for good when he rejoined (until the next load)
    if (Members[slot]) Entity::ClearAllPotionEffects(Members[slot]);
    SaveEntity::BenchParty(this);
    if (Members[slot] == NULL) return false;
    CheckFlags(Members[slot]->ID, true, false);
    RemoveMember(slot, 0);
    ScoochMembers();
    return true;
}

// Take every member out of the party.
void Party::RemoveAllMembers() {
    for (u32 i = 0; i < MAXPARTY; i++) RemoveMember(i, 0);
}

// Is character `id` in the party?
u8 Party::IsCharacterInParty(ItemID id) {
    for (u16 i = 0; i < MAXPARTY; i++) {
        if (Members[i] && Members[i]->ID == id) return true;
    }
    return false;
}

// Take the dead members out of the party (their equipment goes to the inventory).
void Party::BringOutYourDead() {
    // PORT (B07, stage L): with the revival enhancement a member who fell gets up with 1 HP, before the deaths are
    // counted, so nothing is erased, stripped or flagged (the game's own healing: Endurance first). Alaron's fall
    // ends the battle before this, unless Q21's enhancement is on.
    // PORT (Q21): with Alaron's fall enhancement he gets up too (he must stay in slot 0: erased, the next member
    // would take his place), whatever its row says by now: turned back to ORIGINAL in the battle's own pause menu while
    // he lay there, and then a flight, he was erased, and the game crashed on the map
    for (u32 i = 0; i < MAXPARTY; i++)
        if (Members[i] && Entity::isDead(Members[i]) && (i == 0 || Port_Enhanced(PORT_ENH_REVIVAL))) {
            Entity::addHP(Members[i], 1);
            Port_Log("revival: %s gets up with %u HP", Members[i]->name, Entity::getHPCurrent(Members[i]));
        }
    CheckDeaths();
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && Entity::isDead(member)) {
            SaveEntity::EraseEntityOfID(member->ID);
            RemoveMember(i, 1);
        }
    }
    ScoochMembers();
}

// Move the members up so the free slots are at the end.
void Party::ScoochMembers() {
    for (u32 i = 0; i < MAXPARTY; i++) {
        if (Members[i] == NULL) {
            u32 free = i;   // the next free slot
            for (u32 j = i + 1; j < MAXPARTY; j++) {
                if (Members[j]) {
                    Members[free++] = Members[j];
                    Members[j] = NULL;
                }
            }
        }
    }
}

// Take off the member's gear (and with `all`, its weapon, armor and shield too).
void Party::StripMember(u8 slot, u32 all) {
    if (Members[slot]) {
        for (u32 i = 0; i < GEARTOTAL; i++) RemoveGearFrom(slot, i);
        if (all) {
            RemoveWeaponsFrom(slot);
            RemoveArmorFrom(slot);
            RemoveShieldFrom(slot);
        }
    }
}

// Remove the member in slot `slot` (stripping it first).
void Party::RemoveMember(u8 slot, u32 all) {
    CharSheet* member = Members[slot];
    if (member) {
        StripMember(slot, all);
        Entity::Free(member);
        HFREE(member, 261);
        Members[slot] = NULL;
        PartySize--;
    }
}

// Is character sheet `chara` a member? (The game says true for any sheet.)
u8 Party::HasEntity(CharSheet* chara) {
    if (!chara) return false;
    for (u32 i = 0; i < MAXPARTY; i++) {
        if (chara == Members[i]) return true;
    }
    return true;
}

// The members' average level.
u32 Party::GetAvgLevel() {
    if (PartySize == 0) return 0;
    u8 total = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) total += CharStats::getModded(Members[i]->Stats, STAT_LV);
    }
    u8 average = total / PartySize;
    return average;
}

// Empty the party inventory.
void Party::ClearInventory() {
    Inventory->Clear();
    Inventory->Reset();
}

// A copy of stat change `st` (NULL for none).
StatMod* CreateStatMod(StatMod* st) {
    if (!st) return NULL;
    StatMod* copy;
    ALLOC(copy, 697);
    copy->stat = st->stat;
    copy->mod = st->mod;
    return copy;
}

// Put item `id` back into the inventory, with stat change `mod` and `charges` spell charges.
void Party::MoveEquipToInventory(ItemID id, StatMod* mod, s8 charges) {
    Inventory->AddItemKeeping(id, charges, mod);   // PORT (K10a): its own slot if its charges or stat change differ
}

// The equip error message for error `error` (1: a general one).
u8 Party::GetEquipError2(u8 error) {
    u8 errors[] = {1, 1, 2, 6, 3, 5, 0, 0, 0xFF};   // pairs: error, message
    STACK_PAD(errors);
    for (u16 i = 0; errors[i] != 0xFF; i += 2) {
        if (errors[i] == error) return errors[i + 1];
    }
    return 1;
}

// In combat: let member `chara` (fighter `slot`) use item `id` from the
// inventory (Niesen can't). Returns true if it could not.
u8 Party::CombatItemCheck1(CharSheet* chara, u8 slot, ItemID id, char*, u32) {
    if (!Inventory->HasItem(id)) return true;
    u8 index = Inventory->GetItemIndex(id);
    u8 potion = GETINDEX(id);
    CombatEntity* cEnt = gCombatP->combatEnts[slot];
    if (cEnt == NULL) return true;
    if (chara->ID == ENTITY_ID(Niesen)) return true;
    cEnt->TakePotion(id, index);
    if (potion < POTION_HEALING) gGlobals.combatBytes[1] = CombatState_19;   // a throwing flask
    return false;
}

void EquipGearWithCharges(Party* p, CharSheet* chara, ItemID id, StatMod* mod, s8 charges);

// The item type -> equip function table (in the data block).
extern itemtype_func itemtype_funcs[];

// Equip the item in inventory slot `invSlot` on member `slot` (the replaced
// item's ID goes to *oId). Returns 0, or an error number (1: not possible,
// 2: the item needs the other aspect).
u8 Party::GetEquipError(u8 slot, char invSlot, ItemID* oId) {
    CharSheet* chara = Members[slot];
    if (chara) {
        ItemInstance* item = &Inventory->GetItemEntry(invSlot)->base;
        if (item) {
            if (item->aspect != ASPECT_NONE && item->aspect != chara->EXP->GetAspect()) return 2;
            u8 type = ITEMIDTYPE(item->id);
            for (u16 i = 0; itemtype_funcs[i].type != 0xFF; i++) {
                if (itemtype_funcs[i].type == type) {
                    // PORT: the table holds plain functions taking the Party first (see itemtype_func in
                    // party.h); the N64 code reached them through a GCC-only member-pointer cast. Same call.
                    return itemtype_funcs[i].func(this, slot, item, chara, oId);
                }
            }
        }
    }
    return 1;
}

// Equip body armor `item` from the inventory on member `chara` (party slot `slot`);
// the replaced item's ID goes to *oId. Returns 0, or an error number.
u8 itemtype_armor(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    ItemID id = item->id;
    u8 error = Entity::ret0(chara, id);
    if (error) return error;
    StatMod* mod = CreateStatMod(item->statMod);
    s8 charges = item->spellCharge ? item->spellCharge->Charges : -1;
    if (!p->Inventory->TakeItemAt(item)) {   // PORT (K10a): the selected one
        if (mod) HFREE(mod, 887);
        return 1;
    }
    if (oId && chara->armor[0]) *oId = chara->armor[0]->base.id;
    error = p->RemoveArmorFrom(slot);
    if (error) p->MoveEquipToInventory(id, mod, charges);
    else {
        Entity::EquipArmor(chara, id, mod);
        chara->armor[0]->base.SetMagicCharges(charges);
        return 0;
    }
    return error;
}

// Equip a shield `item` from the inventory on member `chara` (party slot `slot`);
// the replaced item's ID goes to *oId. Returns 0, or an error number.
u8 itemtype_sheild(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    ItemID id = item->id;
    u8 error = Entity::NoSheildSkill(chara, id);
    if (error) return error;
    StatMod* mod = CreateStatMod(item->statMod);
    s8 charges = item->spellCharge ? item->spellCharge->Charges : -1;
    if (!p->Inventory->TakeItemAt(item)) {   // PORT (K10a): the selected one
        if (mod) HFREE(mod, 946);
        return 1;
    }
    if (oId && chara->armor[1]) *oId = chara->armor[1]->base.id;
    error = p->RemoveShieldFrom(slot);
    if (error) p->MoveEquipToInventory(id, mod, charges);
    else {
        Entity::EquipSheild(chara, id, mod);
        chara->armor[1]->base.SetMagicCharges(charges);
        return 0;
    }
    return error;
}

// Equip weapon `item` from the inventory on member `chara` (party slot `slot`);
// the replaced weapon's ID goes to *oId. Returns 0, or an error number.
u8 itemtype_weapon(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    ItemID id = item->id;
    u8 error = Entity::canEquipWeapon(chara, id);
    if (error) return p->GetEquipError2(error);
    StatMod* mod = CreateStatMod(item->statMod);
    s8 charges = item->spellCharge ? item->spellCharge->Charges : -1;
    if (!p->Inventory->TakeItemAt(item)) {   // PORT (K10a): the selected one
        if (mod) HFREE(mod, 1005);
        return 1;
    }
    if (oId && chara->weapons) *oId = chara->weapons->base.id;
    error = p->RemoveWeaponsFrom(slot);
    if (error) {
        p->MoveEquipToInventory(id, mod, charges);
        return error;
    }
    Entity::EquipWeapon(chara, id, mod);
    chara->weapons->base.SetMagicCharges(charges);
    if (gGlobals.combatBytes[0] == CombatState_14) gCombatP->combatEnts[slot]->ResetForAction();   // show the new weapon
    return 0;
}
extern u32 gInTrek;

// Scrolls: on the map read it (UseScroll); in the menus only scrolls with a
// spell can be equipped. Returns 0, or an error number.
u8 itemtype_scroll(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    if (gInTrek) return p->UseScroll(slot, (GearInstance*)item, chara);
    Gear_RAM* gear = &gItemDBp->Gear[search_item_array(item->id)];
    if (gear->spell == SpellInd_NONE) return 1;
    return p->GetEquipError3(slot, item, chara, 3, oId);
}

// Rings: put on (up to 2). Returns 0, or an error number.
u8 itemtype_ring(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    return p->GetEquipError3(slot, item, chara, 2, oId);
}

// Equip gear `item` (helmet, cloak, gloves, ...) from the inventory on member
// `chara` (party slot `slot`), replacing the worn piece of the same type (its
// ID goes to *oId). Returns 0, or an error number.
u8 itemtype_gear(Party* p, u8 slot, ItemInstance* item, CharSheet* chara, ItemID* oId) {
    ItemID id = item->id;
    u8 error = p->GetEquipError2(Entity::GearMinStatCheck(chara, id));
    if (error) return error;
    StatMod* mod = CreateStatMod(item->statMod);
    s8 charges = item->spellCharge ? item->spellCharge->Charges : -1;
    if (!p->Inventory->TakeItemAt(item)) {   // PORT (K10a): the selected one
        if (mod) HFREE(mod, 1111);
        return 1;
    }
    CharGear* gear = chara->pItemList;
    u32 i = 0;
    u8 type = ITEMIDTYPE(id);   // a byte (found by the permuter)
    for (; i < gear->maxItems; i++) {   // PORT (U13, sweep 3 A-01): every slot (a gap hid the last piece)
        GearInstance* worn = gear->pItem[i];
        if (worn && ITEMIDTYPE(worn->base.id) == type) {
            if (oId) *oId = worn->base.id;
            error = p->RemoveGearFrom(slot, i);
            if (error) {
                p->MoveEquipToInventory(id, mod, charges);
                return error;
            }
            break;
        }
    }
    EquipGearWithCharges(p, chara, id, mod, charges);
    return 0;
}

// The item type -> equip function table, read from the ROM (0x800E2ED8, ROM 0xE3AD8; 12-byte entries:
// type, then a GCC 2.x member-function pointer to the function). Ends with type 0xFF.
// PORT: was extern (N64 data block); values from the US Rev 1 ROM.
itemtype_func itemtype_funcs[] = {
    {5, itemtype_armor},   {6, itemtype_sheild}, {7, itemtype_weapon},
    {9, itemtype_gear},    {10, itemtype_gear},  {11, itemtype_gear},  {13, itemtype_gear},
    {14, itemtype_gear},   {15, itemtype_gear},  {19, itemtype_gear},
    {17, itemtype_scroll}, {12, itemtype_ring},
    {0xFF, NULL},
};

// Put gear `id` on `chara` (with stat change `mod` and `charges` spell charges).
void EquipGearWithCharges(Party* p, CharSheet* chara, ItemID id, StatMod* mod, s8 charges) {
    CharGear* gear = chara->pItemList;
    // PORT (K10, B17): the slot EquipGear fills (the ROM looked the item up by ID, so with two of the same wand
    // worn the second one's charges went to the first)
    s32 slot = gear->FindFreeSlot();
    Entity::EquipGear(chara, id, mod);
    if (slot < 0 || !gear->pItem[slot] || gear->pItem[slot]->base.id != id) slot = (s16)gear->GetSlotByID(id);
    if (slot >= 0 && gear->pItem[slot]->base.spellCharge) gear->pItem[slot]->base.SetMagicCharges(charges);
}

// Read scroll `item` (outside combat): member `chara` learns its spell if it
// has the Wizard skill, a high enough level and the right school. Returns
// true (and shows why) if it didn't work.
bool Party::UseScroll(u8 slot, GearInstance* item, CharSheet* chara) {
    s8 wizard = chara->Skills->capSkillBaseMax(SKILL_Wizard);
    if (wizard < 0) {
        Color32 text1;
        STACK_PAD(text1);
        Color32 box1;
        STACK_PAD(box1);
        Color32* textColor = &text1;
        SET_COLOR(*textColor, COLOR_OFFWHITE);
        SET_COLOR(box1, COLOR_DARKGRAY_T);
        TextBox_Centered(Cstring(LearnMagicOnlyWizard), 150, textColor, &box1, true);
        return true;
    }
    ItemID id = item->base.id;
    Gear_RAM* gear = &gItemDBp->Gear[search_item_array(id)];
    if (gear->spell == SpellInd_NONE) {
        Color32 text2;
        STACK_PAD(text2);
        Color32 box2;
        STACK_PAD(box2);
        SET_COLOR(text2, COLOR_OFFWHITE);
        SET_COLOR(box2, COLOR_DARKGRAY_T);
        TextBox_Centered("The enchantment on this scroll can only be used to re-light the Port Saiid Lighthouse.", 150, &text2, &box2, true);
        return true;
    }
    ItemID spellID = IDSpell(SpellList[gear->spell]);
    u8 found = false;
    if (chara->spellbook->HaveSpell(spellID, &found)) {
        Gsprintf(Cstring(LearnMagicKnows), chara->name);
        Color32 text3;
        STACK_PAD(text3);
        Color32 box3;
        STACK_PAD(box3);
        SET_COLOR(text3, COLOR_OFFWHITE);
        SET_COLOR(box3, COLOR_DARKGRAY_T);
        TextBox_Centered(gGlobals.text, 150, &text3, &box3, true);
        return true;
    }
    SpellRAM* spell = &gSpellDBp->spells[gear->spell];
    if (wizard < spell->wizard) {
        Color32 text4;
        STACK_PAD(text4);
        Color32 box4;
        STACK_PAD(box4);
        SET_COLOR(text4, COLOR_OFFWHITE);
        SET_COLOR(box4, COLOR_DARKGRAY_T);
        TextBox_Centered(Cstring(LearnMagicMoreWizard), 150, &text4, &box4, true);
        return true;
    }
    u8 school = chara->EXP->school;
    if (school != SCHOOL_Chaos && spell->school != SCHOOL_NONE && school != spell->school) {
        Color32 text5;
        STACK_PAD(text5);
        Color32 box5;
        STACK_PAD(box5);
        SET_COLOR(text5, COLOR_OFFWHITE);
        SET_COLOR(box5, COLOR_DARKGRAY_T);
        TextBox_Centered(Cstring(LearnMagicWrongSchool), 150, &text5, &box5, true);
        return true;
    }
    chara->spellbook->NewSpell(spellID, 1);
    Gsprintf(Cstring(LearnMagicLearned), chara->name, spell->name);
    Color32 text6;
    STACK_PAD(text6);
    Color32 box6;
    STACK_PAD(box6);
    SET_COLOR(text6, COLOR_OFFWHITE);
    SET_COLOR(box6, COLOR_DARKGRAY_T);
    TextBox_Centered(gGlobals.text, 150, &text6, &box6, true);
    Inventory->TakeItem(id, 1);
    return false;
}

// Give inventory item `item` the stat change and spell charges of the piece taken off.
void UpdateItemStatCharges(ItemInstance* item, StatMod* mod, s8 charges) {
    if (item->statMod) HFREE(item->statMod, 1362);
    item->statMod = mod;
    if (charges != -1) item->spellCharge->Charges = charges;
}

// Take off the member's body armor and put it in the inventory. Returns 0, or an error number.
u8 Party::RemoveArmorFrom(u8 slot) {
    if (gGlobals.combatBytes[0] == CombatState_14) return 3;   // not in combat
    CharSheet* chara = Members[slot];
    if (!chara) return 1;
    ArmorInstance* armor = chara->armor[0];
    if (!armor) return 0;
    StatMod* mod = CreateStatMod(armor->base.statMod);
    s8 charges = armor->base.spellCharge ? armor->base.spellCharge->Charges : -1;
    // PORT (K10a): back to the inventory with its own charges and stat change (the ROM wrote them over the stack's)
    if (Inventory->AddItemKeeping(armor->base.id, charges, mod) == -1) return 1;
    Entity::RemoveArmor(chara);
    return 0;
}

// Take off the member's shield and put it in the inventory. Returns 0, or an error number.
u8 Party::RemoveShieldFrom(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 1;
    if (gGlobals.combatBytes[0] == CombatState_14) return 3;   // not in combat
    ArmorInstance* armor = chara->armor[1];
    if (!armor) return 0;
    StatMod* mod = CreateStatMod(armor->base.statMod);
    s8 charges = armor->base.spellCharge ? armor->base.spellCharge->Charges : -1;
    // PORT (K10a): back to the inventory with its own charges and stat change (the ROM wrote them over the stack's)
    if (Inventory->AddItemKeeping(armor->base.id, charges, mod) == -1) return 1;
    Entity::RemoveShield(chara);
    return 0;
}

// Take off the member's weapon and put it in the inventory (not the Archmage
// staff). Returns 0, or an error number.
u8 Party::RemoveWeaponsFrom(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 1;
    WeaponInstance* weapon = chara->weapons;
    if (!weapon) return 0;
    if (WEAPON_ID(ArchmageStaff) == weapon->base.id) return 0;   // Niesen's staff stays
    StatMod* mod = CreateStatMod(weapon->base.statMod);
    s8 charges = weapon->base.spellCharge ? weapon->base.spellCharge->Charges : -1;
    // PORT (K10a): back to the inventory with its own charges and stat change (the ROM wrote them over the stack's)
    if (Inventory->AddItemKeeping(weapon->base.id, charges, mod) == -1) return 1;
    Entity::UnequipWeapons(chara);
    if (gGlobals.combatBytes[0] != CombatState_14) return 0;
    if (gCombatP == NULL) return 0;
    if (gCombatP->combatEnts == NULL) return 0;   // in combat: show the empty hands
    CombatEntity* cEnt = gCombatP->combatEnts[slot];
    if (cEnt == NULL) return 0;
    cEnt->AtkType = 0;
    cEnt->ShowWeaponSheild();
    return 0;
}

// Take off the member's gear piece in gear slot `index` and put it in the
// inventory. Returns 0, or an error number.
u8 Party::RemoveGearFrom(u8 slot, u8 index) {
    CharSheet* chara = Members[slot];
    if (!chara) return 1;
    if (index >= GEARTOTAL) return 1;
    if (!chara->pItemList) return 1;
    GearInstance* gear = chara->pItemList->pItem[index];
    if (!gear) return 1;
    StatMod* mod = CreateStatMod(gear->base.statMod);
    s8 charges = gear->base.spellCharge ? gear->base.spellCharge->Charges : -1;
    // PORT (K10a): back to the inventory with its own charges and stat change (the ROM wrote them over the stack's)
    if (Inventory->AddItemKeeping(gear->base.id, charges, mod) == -1) return 1;
    Entity::UnequipGear(chara, index);
    return 0;
}

// A diplomacy check: the best Intelligence and the party's Diplomat skill against 1d100.
u32 Party::DiplomatCheck() {
    u8 bestInt = 0;
    u8 skill = 0;
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && !Entity::isDead(member)) {
            u8 intel = CharStats::getModded(member->Stats, STAT_INT);
            if (bestInt < intel) bestInt = intel;
            skill += member->Skills->getModdedSkill(SKILL_Diplomat);
        }
    }
    u16 target = bestInt * 3 + skill * 10 + 50;
    u16 roll = RollD(1, 100);
    if (roll >= target) return 0;
    return gSkillCheck(target - roll);
}

// A lore check: the best Intelligence and the party's Loremaster skill against 1d100.
s32 Party::LoremasterCheck() {
    u8 bestInt = 0;
    u8 skill = 0;
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && !Entity::isDead(member)) {
            u8 intel = CharStats::getModded(member->Stats, STAT_INT);
            if (bestInt < intel) bestInt = intel;
            skill += member->Skills->getModdedSkill(SKILL_Loremaster);
        }
    }
    u16 target = bestInt * 3 + skill * 6;
    u16 roll = RollD(1, 100);
    if (roll >= target) return 0;
    return gSkillCheck(target - roll);
}

// A lore check by the best loremaster alone (unused).
u32 Party::UnusedLoremasterCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Loremaster);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    if (!member) return 0;
    u8 skill = member->Skills->getModdedSkill(SKILL_Loremaster);
    u16 target = (skill * 3 + CharStats::getModded(member->Stats, STAT_INT)) * 2;
    u16 roll = RollD(1, 100);
    if (roll < target) return gSkillCheck(target - roll);
    return 0;
}

// Armor crafting: member `slot`'s Mechanic skill, Intelligence and Dexterity
// against 1d100; success costs Stamina (5 - skill, at least 1). Returns the
// skill check's result, or 0.
u8 Party::ArmorCraftCheck(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 0;
    s8 mechanic = chara->Skills->getModdedSkill(SKILL_Mechanic);
    s32 intel = CharStats::getModded(chara->Stats, STAT_INT);
    s32 dex = CharStats::getModded(chara->Stats, STAT_DEX);
    s32 sum = intel + dex;
    u16 target = (mechanic * 5 + sum) * 2;
    COMPILER_BARRIER();   // the ROM sets up RollD's arguments only after the target
    u16 value = RollD(1, 100);   // the roll, then the Stamina cost
    if (value < target) {
        u32 result = gSkillCheck(target - value);
        COMPILER_BARRIER();   // the ROM saves the result before working out the cost
        s32 cost = 5 - mechanic;
        if (cost <= 0) cost = 1;
        value = cost;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < value) return 0;
        Entity::DecreaseHP(chara, value);
        gPortStaminaPaid = value;   // PORT (U104): for the message
        return result;
    }
    return 0;
}

// The same check with a cost of 15 - skill (unused).
u32 Party::UnusedMechanicCheck(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 0;
    s8 mechanic = chara->Skills->getModdedSkill(SKILL_Mechanic);
    s32 intel = CharStats::getModded(chara->Stats, STAT_INT);
    s32 dex = CharStats::getModded(chara->Stats, STAT_DEX);
    s32 sum = intel + dex;
    u16 value = (mechanic * 5 + sum) * 2;
    u16 roll = RollD(1, 100);
    if (roll < value) {
        u32 result = gSkillCheck(value - roll);
        u16 cost = 15 - mechanic;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < cost) return 0;
        Entity::DecreaseHP(chara, cost);
        return (u8)result;
    }
    return 0;
}

// Haggle with a merchant: the living member with the best Merchant skill
// (it pays 15 - skill Stamina) lowers the merchant's skill `merchSkill` by its
// own. Returns the merchant's skill that is left * 0.05 (the price factor).
// PORT (K5, E02): the factor's floor. A shop buys at price * (1 + b) and sells at price * (1 - b) / 2, so below
// -1/3 (the party's best Merchant 7+ above the shop's) it paid more for an item than it sold it for: the buy/sell
// loop. -0.30 caps the discount at 30% (the shop then buys back at 65%), with a margin over the exact break-even.
#define PORT_BARTER_FLOOR (-0.30f)
float Port_BarterFloor(float b) { return b < PORT_BARTER_FLOOR ? PORT_BARTER_FLOOR : b; }

float Party::Barter(u8 merchInt, u8 merchSkill) {
    u32 best = MAXPARTY;   // none yet
    s32 bestSkill = 0;
    u8 i = 0;   // (set twice, as the ROM's code shows: found by the permuter)
    for (i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && !Entity::isDead(member)) {
            s32 skill = member->Skills->getModdedSkill(SKILL_Merchant);
            if (skill && bestSkill <= skill) {
                bestSkill = skill;
                best = i;
            }
        }
    }
    gPortBarterTired = false;   // PORT (N3, Q13): for the value line's note
    gPortBarterCost = 0;        // PORT (U103): and what the haggle cost
    if (best != MAXPARTY) {
        CharSheet* member = Members[best];
        s16 cost = 15 - bestSkill;
        gPortBarterCost = cost;
        if (CharStats::getModded(member->Stats, STAT_STAM) < cost) {
            // PORT (U105, Jeremy 2026-12-08): the best Merchant is too tired: the next best living Merchant who can pay
            // haggles instead, with their own skill and cost (as shipped nobody did: the shop's full markup)
            u32 next = MAXPARTY;
            s32 nextSkill = 0;
            for (u32 j = 0; j < MAXPARTY; j++) {
                CharSheet* m = Members[j];
                if (!m || j == best || Entity::isDead(m)) continue;
                s32 s = m->Skills->getModdedSkill(SKILL_Merchant);
                if (s && nextSkill <= s && CharStats::getModded(m->Stats, STAT_STAM) >= 15 - s) { nextSkill = s; next = j; }
            }
            if (next == MAXPARTY) {
                gPortBarterTired = true;
                Port_HaggleNoteSet(member->name, cost, true);   // PORT (Jeremy, 2026-12-14): said at the top
                return merchSkill * 0.05f;
            }
            Port_Log("haggle: %s too tired (needs %d): %s haggles (Merchant %d)", member->name, cost, Members[next]->name, nextSkill);
            member = Members[next];
            bestSkill = nextSkill;
            cost = 15 - bestSkill;
            gPortBarterCost = cost;
        }
        Entity::DecreaseHP(member, cost);
        Port_HaggleNoteSet(member->name, cost, false);   // PORT (Jeremy, 2026-12-14): said at the top
        return Port_BarterFloor((merchSkill - bestSkill) * 0.05f);   // PORT (K5, E02): floored
    }
    return merchSkill * 0.05f;
}

// The camp ambush check: the member with the best Ranger skill that can pay
// the Stamina cost (5 - skill, at least 1) rolls Intelligence * 3 + skill * 10
// against 1d100 and pays the cost on success. Returns 2 if nobody has the
// skill, else the skill check's result (0 if it failed).
u8 Party::AmbushDamage() {
    u32 best = MAXPARTY;   // none yet
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 skill = Members[i]->Skills->getModdedSkill(SKILL_Ranger);
            s32 cost = 5 - skill;
            if (cost <= 0) cost = 1;
            u8 stamina = cost;
            if (bestSkill < skill && CharStats::getModded(Members[i]->Stats, STAT_STAM) >= stamina) {
                bestSkill = skill;
                best = i;
            }
        }
    }
    if (!bestSkill) return 2;
    if (best == MAXPARTY) return 0;
    CharSheet* chara = Members[best];
    u16 target = CharStats::getModded(chara->Stats, STAT_INT) * 3 + bestSkill * 10;
    COMPILER_BARRIER();   // the ROM sets up RollD's arguments only after the target
    u16 value = RollD(1, 100);   // the roll, then the Stamina cost
    if (value < target) {
        u32 result = gSkillCheck(target - value);
        COMPILER_BARRIER();   // the ROM saves the result before working out the cost
        s32 cost = 5 - bestSkill;
        if (cost <= 0) cost = 1;
        value = cost;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < value) return 0;
        Entity::DecreaseHP(chara, value);
        gPortStaminaPaid = value;   // PORT (U104): for the message
        return result;
    }
    return 0;
}


// A Ranger check (unused): the member with the best Ranger skill rolls
// Intelligence * 3 + skill * 10 against 1d100. Returns the skill check's
// result, or 0.
u32 Party::UnusedRangerCheck() {
    u32 best = MAXPARTY;   // none yet
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 skill = Members[i]->Skills->getModdedSkill(SKILL_Ranger);
            if (bestSkill < skill) {
                bestSkill = skill;
                best = i;
            }
        }
    }
    if (!bestSkill) return 0;
    if (best == MAXPARTY) return 0;
    if (!Members[best]) return 0;
    u16 target = CharStats::getModded(Members[best]->Stats, STAT_INT) * 3 + bestSkill * 10;
    u16 roll = RollD(1, 100);
    if (roll < target) return (u8)gSkillCheck(target - roll);
    return 0;
}

// The same Ranger check (unused), but only members that can pay the Stamina
// cost (5 - skill, at least 1) count, and nothing is paid.
u8 Party::UnusedRangerCheck3() {
    u32 best = MAXPARTY;   // none yet
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 skill = Members[i]->Skills->getModdedSkill(SKILL_Ranger);
            s32 cost = 5 - skill;
            if (cost <= 0) cost = 1;
            u8 stamina = cost;
            if (bestSkill < skill && CharStats::getModded(Members[i]->Stats, STAT_STAM) >= stamina) {
                bestSkill = skill;
                best = i;
            }
        }
    }
    if (!bestSkill) return 0;
    if (best == MAXPARTY) return 0;
    if (!Members[best]) return 0;
    u16 target = CharStats::getModded(Members[best]->Stats, STAT_INT) * 3 + bestSkill * 10;
    u16 roll = RollD(1, 100);
    if (roll < target) return gSkillCheck(target - roll);
    return 0;
}

// A Ranger check by member `slot`: Intelligence, skill and Stamina against 1d100.
u8 Party::GetMemberRangerIntStam(u8 slot) {
    CharSheet* member = Members[slot];
    if (!member) return 0;
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    s32 skill = member->Skills->getModdedSkill(SKILL_Ranger);
    u16 target = intel * 3 + skill * 10 + CharStats::getModded(member->Stats, STAT_STAM);
    u16 roll = RollD(1, 100);
    if (roll < target) return gSkillCheck(target - roll);
    return 0;
}

// A Mechanic check with the party's best Intelligence * 2 + skill * 5 (unused).
u8 Party::MechanicCheckUnused() {
    s32 best = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            s16 value = CharStats::getModded(Members[i]->Stats, STAT_INT) * 2 +
                        Members[i]->Skills->getModdedSkill(SKILL_Mechanic) * 5;
            if (best < value) best = value;
        }
    }
    u16 roll = RollD(1, 100);
    if (roll < best) return gSkillCheck(best - roll);
    return 0;
}

// Disarm a trap with member `slot`: Mechanic skill and Intelligence against
// 1d100; success costs Stamina (10 - skill, at least 1). Returns the skill
// check's result, or 0. (Unused copy of DisarmDamage.)
u8 Party::DisarmDamageUnused(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 0;
    s32 mechanic IN_REG("$18") = chara->Skills->getModdedSkill(SKILL_Mechanic);   // the ROM keeps it in $s2
    u16 target = CharStats::getModded(chara->Stats, STAT_INT) * 4 + mechanic * 10;
    COMPILER_BARRIER();   // the ROM sets up RollD's arguments only after the target
    u16 value = RollD(1, 100);   // the roll, then the Stamina cost
    if (value < target) {
        u32 result = gSkillCheck(target - value);
        COMPILER_BARRIER();   // the ROM saves the result before working out the cost
        s32 cost = 10 - mechanic;
        if (cost <= 0) cost = 1;
        value = cost;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < value) return 0;
        Entity::DecreaseHP(chara, value);
        return result;
    }
    return 0;
}

// Disarm a trap with member `slot`: Mechanic skill and Intelligence against
// 1d100; success costs Stamina (10 - skill, at least 1). Returns the skill
// check's result, or 0.
u8 Party::DisarmDamage(u8 slot) {
    CharSheet* chara = Members[slot];
    if (!chara) return 0;
    s32 mechanic IN_REG("$18") = chara->Skills->getModdedSkill(SKILL_Mechanic);   // the ROM keeps it in $s2
    u16 target = CharStats::getModded(chara->Stats, STAT_INT) * 4 + mechanic * 10;
    COMPILER_BARRIER();   // the ROM sets up RollD's arguments only after the target
    u16 value = RollD(1, 100);   // the roll, then the Stamina cost
    if (value < target) {
        u32 result = gSkillCheck(target - value);
        COMPILER_BARRIER();   // the ROM saves the result before working out the cost
        s32 cost = 10 - mechanic;
        if (cost <= 0) cost = 1;
        value = cost;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < value) return 0;
        Entity::DecreaseHP(chara, value);
        gPortStaminaPaid = value;   // PORT (U104): for the message
        return result;
    }
    return 0;
}

// The secret door check: the party's best Intelligence * 3 + Thief skill * 10
// against 1d100 (every member slot must be filled).
u8 Party::SecretLock() {
    s32 best = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        s16 value = CharStats::getModded(Members[i]->Stats, STAT_INT) * 3 +
                    Members[i]->Skills->getModdedSkill(SKILL_Theif) * 10;
        if (best < value) best = value;
    }
    u16 roll = RollD(1, 100);
    if (roll < best) return gSkillCheck(best - roll);
    return 0;
}

// A dialogue Troubadour check: the member with the best Troubadour skill (the
// last one on a tie) rolls skill + Dexterity * 3 against 1d100. Returns the
// skill check's result, or 0.
u8 Party::TroubadourCheck() {
    u8 best = MAXPARTY;   // none yet
    s32 bestSkill = 0;
    for (u32 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 skill = Members[i]->Skills->getModdedSkill(SKILL_Troubador);
            if (bestSkill <= skill) {
                bestSkill = skill;
                best = i;
            }
        }
    }
    if (best == MAXPARTY) return 0;
    if (!bestSkill) return 0;
    if (!Members[best]) return 0;
    u16 target = bestSkill + CharStats::getModded(Members[best]->Stats, STAT_DEX) * 3;
    u16 roll = RollD(1, 100);
    if (roll >= target) return 0;
    return gSkillCheck(target - roll);
}
// A Warrior check by member `slot`: Intelligence, skill and Stamina against 1d100.
u8 Party::GetMemberWarriorIntStam(u8 slot) {
    CharSheet* member = Members[slot];
    if (!member) return 0;
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    s32 skill = member->Skills->getModdedSkill(SKILL_Warrior);
    u16 target = intel + skill * 7 + CharStats::getModded(member->Stats, STAT_STAM);
    u16 roll = RollD(1, 100);
    if (roll < target) return gSkillCheck(target - roll);
    return 0;
}

// A/B button on the healing result box: close it.
BaseWidget* healing_widget_AB_func(BaseWidget* x, BaseWidget* box) {
    gPopupWidget = NULL;
    WHANDLE->FreeWidget(box);
    if (box) delete box;
    return NULL;
}

// Show the result of a healing (in combat in the combat text box).
void healing_result_widget(char* txt) {
    if (gGlobals.gameStateA == GameStateA_Combat) {
        if (gCombatP) copy_string_to_combat_textbox(gCombatP, txt, 0);
    } else {
        Color32 text;
        STACK_PAD(text);
        Color32 box;
        STACK_PAD(box);
        Color32* textColor = &text;
        SET_COLOR(*textColor, COLOR_OFFWHITE);
        SET_COLOR(box, COLOR_DARKGRAY_T);
        BaseWidget* widget = TextBox_Centered(txt, 150, textColor, &box, true);
        widget->AButtonFunc = healing_widget_AB_func;
        widget->BButtonFunc = healing_widget_AB_func;
        widget->CDownButtonFunc = NULL;
        widget->CUpButtonFunc = NULL;
        gPopupWidget = widget;
    }
}

// PORT (U103, U104): the cost shown (BATTLE INFO in a battle, STAMINA COSTS elsewhere): "Godric is too tired (needs 4
// Stamina)." in place of the bare "fails".
static void Port_TiredText(CharSheet* user, int cost) {
    Gsprintf("%s is too tired.", user->name);
    Port_StaminaNeedsText(gGlobals.text, sizeof gGlobals.text, cost);
}

// Heal with the Healer skill: member `userSlot` pays 3 Stamina and gives
// member `targetSlot` 2 * skill + 5 hit points. Returns the message to show.
char* Party::PrintHeal(u8 userSlot, u8 targetSlot) {
    CharSheet* user = Members[userSlot];
    CharSheet* target = Members[targetSlot];
    if (!user || !target) return Cstring(InvalidMember);
    u16 before = Entity::getHPCurrent(target);
    if (before == (u16)Entity::getHPMax(target)) {
        Gsprintf(Cstring(HealMenuMaxHP), target->name);
        return gGlobals.text;
    }
    if (gGlobals.gameStateA == GameStateA_Combat && gGlobals.ShadowIndex != 0xFF)
        return Cstring(HealMenuShadow);
    s8 skill = user->Skills->getModdedSkill(SKILL_Healer);
    gPortStaminaPaid = 0;   // PORT (U104)
    if (CharStats::getModded(user->Stats, STAT_STAM) >= 3) {
        Entity::DecreaseHP(user, 3);
        gPortStaminaPaid = 3;   // PORT (U104)
        Entity::addHP(target, skill * 2 + 5);
        s16 healed = Entity::getHPCurrent(target) - before;
        if (healed > 0) {
            Gsprintf(Cstring(HealMenuHealBy), user->name, target->name, healed);
            if (Port_StaminaShownHere()) Port_StaminaPaidText(gGlobals.text, sizeof gGlobals.text);   // PORT (U104)
            return gGlobals.text;
        }
    } else if (Port_StaminaShownHere()) {   // PORT (U103, U104): say why
        Port_TiredText(user, 3);
        return gGlobals.text;
    }
    Gsprintf(Cstring(HealMenuFail), user->name);
    return gGlobals.text;
}

// Heal member `targetSlot` with member `userSlot`'s hands and show the result.
void Party::DoHandsHeal(u8 userSlot, u8 targetSlot) {
    healing_result_widget(PrintHeal(userSlot, targetSlot));
}

// Show the herbs being used up in the inventory menu.
void herb_func(void) {
    WidgetInvShop* invMenu = PauseSub->dollmenu->lists->invMenu;
    invMenu->SetHighlight(itemID_array[ItemInd_Herb], 1, 0xFF);
    invMenu->SortB();
    invMenu->Tick();
    invMenu->scrollMenu->Update();
}

// Heal with a herb: member `userSlot` uses up a herb and pays 5 - Healer skill
// Stamina (at least 1), then rolls Intelligence * 4 + skill * 11 against
// 1d100; member `targetSlot` gets 4 hit points per success level. Returns the
// message to show.
char* Party::HerbHeal(u8 userSlot, u8 targetSlot) {
    CharSheet* user = Members[userSlot];
    CharSheet* target;
    if (!user || !(target = Members[targetSlot])) return Cstring(InvalidMember);
    s8 skill = user->Skills->getModdedSkill(SKILL_Healer);
    s32 stamina = 5 - skill;
    if (stamina <= 0) stamina = 1;
    s16 value = stamina;   // the Stamina cost, then the chance, then the HP to heal
    // `hp` is the HP before, then how much was healed: one variable for both, as in the ROM.
    s16 hp = Entity::getHPCurrent(target);
    if (hp == Entity::getHPMax(target)) {
        Gsprintf(Cstring(HealMenuMaxHP), target->name);
        return gGlobals.text;
    }
    // PORT (U15, sweep 4 C4-04): the ROM took the herb first, so a heal that failed for want of Stamina (or with the
    // Shadow in the battle) still used it up. Look for one, check, then take it.
    if (Inventory->GetItemIndex(itemID_array[ItemInd_Herb]) == -1) {
        Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    gPortStaminaPaid = 0;   // PORT (U104)
    if (CharStats::getModded(user->Stats, STAT_STAM) < value) {
        if (Port_StaminaShownHere()) Port_TiredText(user, value);   // PORT (U103, U104): say why
        else Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    if (gGlobals.gameStateA == GameStateA_Combat && gGlobals.ShadowIndex != 0xFF)
        return Cstring(HealMenuShadow);
    if (!Inventory->TakeItem(itemID_array[ItemInd_Herb], 1)) {
        Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    if (!gCombatP) herb_func();
    Entity::DecreaseHP(user, value);
    gPortStaminaPaid = value;   // PORT (U104)
    value = CharStats::getModded(user->Stats, STAT_INT) * 4 + skill * 11;
    u16 roll = RollD(1, 100);
    Gsprintf(Cstring(HealMenuFail), user->name);
    if (roll < value) {   // (PORT (U104): the ROM returned the failure here; the cost is added below either way)
        value = gSkillCheck(value - roll) * 4;
        Entity::addHP(target, value);
        hp = Entity::getHPCurrent(target) - hp;
        if (hp) Gsprintf(Cstring(HealMenuHealBy), user->name, target->name, hp);
    }
    if (Port_StaminaShownHere()) Port_StaminaPaidText(gGlobals.text, sizeof gGlobals.text);   // PORT (U104)
    return gGlobals.text;
}

// Heal member `targetSlot` with a herb by member `userSlot` and show the result.
void Party::DoHerbHeal(u8 userSlot, u8 targetSlot) {
    healing_result_widget(HerbHeal(userSlot, targetSlot));
}

// Restore a lost stat with a herb: member `userSlot` uses up a herb and pays
// 15 - Healer skill Stamina, then rolls Intelligence * 2 + skill * 5 against
// 1d100; member `targetSlot` gets back 2 points of stat `stat` per success
// level (up to its base value). Returns the message to show.
char* Party::HealingFunc2(u8 userSlot, u8 targetSlot, u8 stat) {
    CharSheet* user = Members[userSlot];
    CharSheet* target;
    if (!user || !(target = Members[targetSlot])) return Cstring(InvalidMember);
    if (!CharStats::someStatCheck(target->Stats, stat)) {
        Gsprintf(Cstring(HealTaskMaxed), target->name, Stat_labels[stat]);
        return gGlobals.text;
    }
    s8 skill = user->Skills->getModdedSkill(SKILL_Healer);
    s32 stamina = 15 - skill;
    if (stamina < 0) stamina = 0;
    s16 value = stamina;   // the Stamina cost, then the chance, then the gain
    // PORT (U15, C4-04): as HerbHeal: the Stamina is checked before the herb is taken
    if (Inventory->GetItemIndex(itemID_array[ItemInd_Herb]) == -1) {
        Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    gPortStaminaPaid = 0;   // PORT (U104)
    if (CharStats::getModded(user->Stats, STAT_STAM) < value) {
        if (Port_StaminaShownHere()) Port_TiredText(user, value);   // PORT (U103, U104): say why
        else Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    if (!Inventory->TakeItem(itemID_array[ItemInd_Herb], 1)) {
        Gsprintf(Cstring(HealMenuFail), user->name);
        return gGlobals.text;
    }
    herb_func();
    Entity::DecreaseHP(user, value);
    gPortStaminaPaid = value;   // PORT (U104)
    value = CharStats::getModded(user->Stats, STAT_INT) * 2 + skill * 5;
    u16 roll = RollD(1, 100);
    Gsprintf(Cstring(HealMenuFail), user->name);
    if (roll >= value) {
        if (Port_StaminaShownHere()) Port_StaminaPaidText(gGlobals.text, sizeof gGlobals.text);   // PORT (U104)
        return gGlobals.text;
    }
    value = gSkillCheck(value - roll) * 2;
    // `n` is the old value, then what was restored: one variable for both, as in the ROM.
    s32 n = CharStats::getModded(target->Stats, stat);
    if (CharStats::getBase(target->Stats, stat) < n + value)
        value = CharStats::getBase(target->Stats, stat) - n;
    CharStats::addModdedHealth(target->Stats, stat, value);
    n = CharStats::getModded(target->Stats, stat) - n;
    if (n > 0)
        Gsprintf(Cstring(RestoredXsYByZ), target->name, Stat_labels[stat], n);
    if (Port_StaminaShownHere()) Port_StaminaPaidText(gGlobals.text, sizeof gGlobals.text);   // PORT (U104)
    return gGlobals.text;
}

// Brew potion `potion` with member `slot`'s Alchemist skill: the recipe's
// spice, herbs and gemstones are used up (and shown in the inventory menu),
// then Intelligence * 3 + skill * 6 is rolled against 1d100. Returns the
// inventory's answer to adding the potion (0 if anything failed).
u32 Party::CraftPotion(u8 slot, u8 potion) {
    WidgetInvShop* invMenu = PauseSub->dollmenu->lists->invMenu;
    potionRecipie* recipe = get_potion_recipie(potion);
    if (!recipe) return 0;
    ItemID* ids = itemID_array;
    CharSheet* chara = Members[slot];
    invMenu->SetHighlight(ids[ItemInd_Spice], recipe->spice, 0xFF);
    invMenu->SetHighlight(ids[ItemInd_Herb], recipe->herb, 0xFF);
    invMenu->SetHighlight(ids[ItemInd_Gemstone], recipe->gemstone, 0xFF);
    if (recipe->spice && !Inventory->TakeItem(ids[ItemInd_Spice], recipe->spice)) return 0;
    if (recipe->herb && !Inventory->TakeItem(ids[ItemInd_Herb], recipe->herb)) return 0;
    if (recipe->gemstone && !Inventory->TakeItem(ids[ItemInd_Gemstone], recipe->gemstone)) return 0;
    s8 skill = chara->Skills->getModdedSkill(SKILL_Alchemist);
    if (skill < recipe->alchemist) return 0;
    u16 target = CharStats::getModded(chara->Stats, STAT_INT) * 3 + skill * 6;
    u16 roll = RollD(1, 100);
    if (roll < target) {
        // (minCheck is 0 in every recipe)
        if (gSkillCheck(target - roll) < recipe->minCheck) return 0;
        u32 ret = Inventory->AddItem(IDPotion(potion), 1);
        if (ret) {
            invMenu->AddItem(IDPotion(potion), 1, 0xFF, FILENAME, 2763);
            invMenu->SortB();
            invMenu->Tick();
            invMenu->scrollMenu->Update();
        }
        return ret;
    }
    return 0;
}

// Pick a lock of level `lock` with the party's best thief (the Thief skill
// must reach the level; it costs 10 - skill Stamina, at least 1). Writes the
// message to `text`; returns true if the lock opened.
bool Party::Lockpicking(u8 lock, char* text) {
    u8 slot = GetMostSkilledMember(SKILL_Theif);
    if (slot == 0xFF) {
        N64strcpy(text, Cstring(LockpickFailParty));
        return false;
    }
    CharSheet* chara = Members[slot];
    if (lock >= 10) {
        sprintf(text, Cstring(LockpickFailLV), Cstring(LockpickFailLV0), chara->name);
        return false;
    }
    s32 skill = chara->Skills->getModdedSkill(SKILL_Theif) < 10 ? chara->Skills->getModdedSkill(SKILL_Theif) : 10;
    if (skill - 1 < lock) {
        s8 missing = lock - skill;
        if (missing < 3) sprintf(text, Cstring(LockpickFailLV), Cstring(LockpickFailLV1), chara->name);
        else if (missing < 6) sprintf(text, Cstring(LockpickFailLV), Cstring(LockpickFailLV2), chara->name);
        else sprintf(text, Cstring(LockpickFailLV), Cstring(LockpickFailLV0), chara->name);
        return false;
    }
    s32 cost = 10 - skill;
    if (cost <= 0) cost = 1;
    if (CharStats::getModded(chara->Stats, STAT_STAM) < cost) {
        sprintf(text, Cstring(LockpickFailStam), chara->name);
        if (Port_StaminaCostsOn()) Port_StaminaNeedsText(text, 0x200, cost);   // PORT (U103, U104; `text` is gGlobals.text)
        return false;
    }
    CharStats::addModdedHealth(chara->Stats, STAT_STAM, -cost);
    sprintf(text, Cstring(LockpickSuccess2), chara->name);
    gPortStaminaPaid = cost;   // PORT (U104)
    if (Port_StaminaCostsOn()) Port_StaminaPaidText(text, 0x200);
    return true;
}

// PORT (U105): member `slot`, picked when the best Thief was too tired, picks lock `lock` (the box offered only members
// whose Thief beats it and who can pay): the cost and the message as Lockpicking's.
bool Party::Port_LockpickingWith(u8 slot, u8 lock, char* text) {
    CharSheet* chara = Members[slot];
    if (!chara) return false;
    s32 skill = chara->Skills->getModdedSkill(SKILL_Theif) < 10 ? chara->Skills->getModdedSkill(SKILL_Theif) : 10;
    s32 cost = Port_StaminaPickCost(skill);
    if (lock >= 10 || skill - 1 < lock || CharStats::getModded(chara->Stats, STAT_STAM) < cost) {
        sprintf(text, Cstring(LockpickFailStam), chara->name);
        return false;
    }
    CharStats::addModdedHealth(chara->Stats, STAT_STAM, -cost);
    sprintf(text, Cstring(LockpickSuccess2), chara->name);
    gPortStaminaPaid = cost;
    if (Port_StaminaCostsOn()) Port_StaminaPaidText(text, 0x200);
    return true;
}

// A Mechanic check (unused): member `slot` rolls (Strength + Dexterity) * 2 +
// 10 + skill * 6 against 1d100; success costs 25 - 2 * skill Stamina (at
// least 1). Returns the skill check's result, or 0.
u8 Party::UnusedMechanic4(u8 slot) {
    CharSheet* chara = Members[slot];
    s8 mechanic = chara->Skills->getModdedSkill(SKILL_Mechanic);
    u16 target = (CharStats::getModded(chara->Stats, STAT_STR) + CharStats::getModded(chara->Stats, STAT_DEX)) * 2 +
                 10 + mechanic * 6;
    COMPILER_BARRIER();   // the ROM sets up RollD's arguments only after the target
    u16 value = RollD(1, 100);   // the roll, then the Stamina cost
    if (value < target) {
        u32 result = gSkillCheck(target - value);
        COMPILER_BARRIER();   // the ROM saves the result before working out the cost
        s32 cost = 25 - mechanic * 2;
        if (cost <= 0) cost = 1;
        value = cost;
        if (CharStats::getModded(chara->Stats, STAT_STAM) < value) return 0;
        Entity::DecreaseHP(chara, value);
        return result;
    }
    return 0;
}

// How much the party's best ranger harvests: (Intelligence + skill * 7) *
// 1d100 / 100, from 0.0 to 1.0.
float Party::HarvestSkill() {
    u8 slot = GetMostSkilledMember(SKILL_Ranger);
    CharSheet* chara;
    if (slot == 0xFF || !(chara = Members[slot])) return 0.0f;
    s32 intel = CharStats::getModded(chara->Stats, STAT_INT);
    // PORT (N4): RANGER HARVEST: SCALED: the plant's amount x (1 + skill / 10). As shipped the value below is
    // clamped to 1.0, which (Intelligence + skill x 7) x d100 / 100 reaches on nearly every roll once Intelligence
    // is above 10: the skill changed nothing.
    if (Port_Enhanced(PORT_ENH_RANGER_HARVEST)) return 1.0f + chara->Skills->getModdedSkill(SKILL_Ranger) * 0.1f;
    float amount = intel + chara->Skills->getModdedSkill(SKILL_Ranger) * 7;
    amount *= RollD(1, 100) / 100.0f;
    if (amount > 1.0f) return 1.0f;
    if (amount < 0.0f) return 0.0f;
    return amount;
}

// Disarm a trap of level `level` with the best mechanic (it takes damage);
// true if it worked.
u8 Party::DisarmSkill(u8 level) {
    u8 slot = DisarmCheck(SKILL_Mechanic, 10);
    if (slot == 0xFF) return false;
    u8 damage = DisarmDamage(slot);
    if (level == 0) return true;
    if (damage == 0) return false;
    return level <= damage;
}

// The unused Ranger check's result scaled down (result / 20).
float Party::UnusedRangerCheck2() {
    return (float)UnusedRangerCheck3() / 20.0f;
}

// Does the party's secret door check reach `difficulty`?
u8 theif_over_B(Party* party, u8 difficulty) {
    return difficulty <= party->SecretLock();
}

// The party's opinion of `item` offered for `price` gold: the best judge
// (Intelligence + Merchant skill * 6) sets how close it gets to the real
// value. Returns one of the 7 price words (price_strings).
char* Party::ApraisePrice(ItemInstance* item, u16 price) {
    u16 best = 0;
    for (u32 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member) {
            u16 judge = CharStats::getModded(member->Stats, STAT_INT) +
                        member->Skills->getModdedSkill(SKILL_Merchant) * 6;
            if (best <= judge) best = judge;
        }
    }
    float rate = (best * best * -0.0186603f + best * 2.366025f + 50.0f) / 100.0f;
    if (rate < 0.0f) rate = 0.0f;
    else if (rate > 125.0f) rate = 125.0f;
    float ratio = item->GetPrice() * rate * 3.0f / price;
    u8 index = ratio > 0.0f ? (s32)(ratio + 0.5) : -(s32)(0.5 - ratio);
    if (index > 6) index = 6;
    return price_strings[index];
}

// The slot of the member best at `skill` who has the Stamina to try a trap of
// level `level` (it costs level - skill, at least 1), or 0xFF.
u8 Party::DisarmCheck(u8 skill, u8 level) {
    u8 best = 0xFF;
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 value = Members[i]->Skills->getModdedSkill(skill);
            s32 cost = level - value;
            if (cost <= 0) cost = 1;
            u8 stamina = cost;
            if (bestSkill < value && stamina <= CharStats::getModded(Members[i]->Stats, STAT_STAM)) {
                bestSkill = value;
                best = i;
            }
        }
    }
    if (bestSkill == 0) return 0xFF;
    return best;
}
// The slot of the member best at `skill` (the last of equals), or 0xFF.
u8 Party::GetMostSkilledMember(u8 skill) {
    u8 best = 0xFF;
    u8 bestSkill = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i]) {
            u8 level = Members[i]->Skills->getModdedSkill(skill);
            if (level >= bestSkill) {
                bestSkill = level;
                best = i;
            }
        }
    }
    return best;
}

// The ambush risk of each terrain type (0: no camping there), in the data
// block (0x800E2F78): 20, 15, 10, 20, 20, 10, 0, 10, 0, 0, 50, 0, 0, 0, 0,
// 0, 0, 10, 0, 0, 30, 30, 30, 0, 15, 0, 0, 20, 0, 0.
float camp_float_array[30];  // PORT: was extern (N64 data block). initial values from ROM 0xE3B78, filled at start-up (port/data_image.h) (size from the N64 layout)

// Is the camp safe tonight? (Only after the party has more than Brenna.) The
// best ranger's skill (up to 10) lowers the chance of trouble, which also
// depends on the terrain: true if the 1d100 roll is at most that chance.
u8 Party::CampCheck() {
    if (!getEventFlag(FLAG_Gwernia2MembersNoBrenna)) return false;
    u8 skill = 0;
    u8 slot = GetMostSkilledMember(SKILL_Ranger);
    if (slot != 0xFF && Members[slot]) {
        s8 ranger = Members[slot]->Skills->getModdedSkill(SKILL_Ranger);
        if (ranger > 0) skill = ranger;
    }
    skill = skill > 10 ? 10 : skill;
    u16 chance = (15.0f - skill) * (1.0f / 15.0f) * camp_float_array[World::getTerrain(TerrainPointer)];
    return RollD(1, 100) <= chance;
}

// Start the ambush at camp.
void Party::CampAmbush() {
    load_camp_ambush();
}

// The Stamina bonus that item `id` gives (0 if none).
u8 get_equip_stamMod(ItemID id) {
    u8 mod = 0;
    switch (ITEMIDTYPE(id)) {
        case DB_ARMOR:
        case DB_SHIELD: {
            ArmorRam* armor = &gArmorDBp->Armor[GETINDEX(id)];
            if (armor->stat == STAT_STAM) mod = armor->statNum;
            break;
        }
        case DB_WEAPON: {
            WeaponRam* weapon = &gWeaponsDB->weapons[GETINDEX(id)];
            if (weapon->stat == STAT_STAM) mod = weapon->statMod;
            break;
        }
        case DB_MISC:
        case DB_HELMET:
        case DB_CLOAK:
        case DB_GLOVE:
        case DB_RING:
        case DB_WAND:
        case DB_BELT:
        case DB_BOOTS:
        case DB_SCROLL:
        case DB_KEYITEM:
        case DB_AMULET: {
            Gear_RAM* gear = &gItemDBp->Gear[search_item_array(id)];
            if (gear->stat == STAT_STAM) mod = gear->StatMod;
            break;
        }
    }
    return mod;
}

// At camp, refill a Stamina-bonus item by `percent` of its full bonus.
void ItemCampStamina(ItemInstance* item, float percent) {
    if (!item) return;
    StatMod* mod = item->statMod;
    if (mod && mod->stat == STAT_STAM) {
        s32 full = get_equip_stamMod(item->id);
        s8 gain = full * percent;
        if (mod->mod + gain <= full) mod->mod += gain;
        else mod->mod = full;
    }
}

// Rest at camp for 8 hours of game time: every living member heals (fully, or
// by half with `halfHeal`), the inventory's Stamina items refill by the same
// part, and the ritual timers run on.
void Party::CampHeal(bool halfHeal) {
    u32 time;
    if (TerrainPointer->daySpeed >= 2) time = HOURS(8) / TerrainPointer->daySpeed;
    else time = HOURS(8);
    float healPercent[] = {1.0f, 0.5f};
    STACK_PAD(healPercent);
    float percent = healPercent[halfHeal];
    u32 i;
    for (i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && !Entity::isDead(member)) Entity::CampHeal(member, percent, time);
    }
    u32 count = Inventory->GetMaxQuantity();
    for (i = 0; i < count; i++) ItemCampStamina(&Inventory->GetItemEntry(i)->base, percent);
    DecRitualTimers(1, time);
    gGlobals.combatBytes[2] = false;
}

// Make camp: an ambush (CampCheck), or a full rest. True if ambushed.
u8 Party::CampAmbushCheck() {
    if (CampCheck()) {
        CampAmbush();
        return true;
    }
    CampHeal(true);
    return false;
}

// (Counted down the ritual timers in older builds; empty in the final game.)
void Party::DecRitualTimers(u32 count, u32 time) {}

// Count how long the player sneaks, walks and runs (`delta` ticks at the
// day's speed); each counter wraps around after some game minutes.
void Party::TickMoveCounters(s32 delta) {
    s32 time = delta * TerrainPointer->daySpeed;
    switch (gPlayer->ani_type) {
        case AniType_Sneak: timeSneaking = (timeSneaking + time) % MINUTES(10); break;
        case AniType_Walk: timeWalking = (timeWalking + time) % MINUTES(30); break;
        case AniType_Run: TimeRunning = (TimeRunning + time) % MINUTES(5); break;
    }
}


// A dialogue skill check with skill `skill` (the party's best try). Returns
// the check's result (0: failed or no such skill).
u32 Party::SkillCheck(u8 skill) {
    switch (skill) {
        case SKILL_Alchemist: return AlchemistCheck();
        case SKILL_Diplomat:
            if (DiplomatCheck() <= 2) return 2;   // a diplomat always gets at least 2
            return DiplomatCheck();
        case SKILL_Healer: return HealerCheck();
        case SKILL_Loremaster: return LoremasterCheck();
        case SKILL_Mechanic: return MechanicCheck();
        case SKILL_Merchant: return MerchantCheck();
        case SKILL_Ranger: return RangerCheck();
        case SKILL_Stealth: return StealthCheck();
        case SKILL_Theif: return ThiefCheck();
        case SKILL_Troubador: return TroubadourCheck();
        case SKILL_Warrior: return WarriorCheck();
        case SKILL_Wizard: return WizardCheck();
    }
    return 0;
}

// The best value of stat `stat` in the party (Members[0] must exist).
u32 Party::BestStat(u8 stat) {
    u8 best = CharStats::getModded(Members[0]->Stats, stat);
    for (u8 i = 1; i < MAXPARTY; i++) {
        if (Members[i] && best < CharStats::getModded(Members[i]->Stats, stat))
            best = CharStats::getModded(Members[i]->Stats, stat);
    }
    return best;
}

// The worst value of stat `stat` in the party (Members[0] must exist).
u32 Party::WorstStat(u8 stat) {
    u8 worst = CharStats::getModded(Members[0]->Stats, stat);
    for (u8 i = 1; i < MAXPARTY; i++) {
        if (Members[i] && CharStats::getModded(Members[i]->Stats, stat) < worst)
            worst = CharStats::getModded(Members[i]->Stats, stat);
    }
    return worst;
}

// Stat `stat` of member `id` (0 if it isn't in the party).
u32 Party::GetMemberStat(ItemID id, u8 stat) {
    for (u8 i = 0; i < MAXPARTY; i++) {
        CharSheet* member = Members[i];
        if (member && member->ID == id) return (u8)CharStats::getModded(member->Stats, stat);
    }
    return 0;
}

// A dialogue Alchemist check by the best alchemist: Intelligence and skill against 1d100.
u32 Party::AlchemistCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Alchemist);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    u16 target = intel * 3 + member->Skills->getModdedSkill(SKILL_Alchemist) * 6;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Healer check by the best healer.
u32 Party::HealerCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Healer);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    u16 target = intel * 3 + member->Skills->getModdedSkill(SKILL_Healer) * 10;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Mechanic check by the best mechanic: Intelligence, Dexterity and skill.
u32 Party::MechanicCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Mechanic);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    s32 dex = CharStats::getModded(member->Stats, STAT_DEX);
    s8 skill = member->Skills->getModdedSkill(SKILL_Mechanic);
    s32 sum = intel + dex;
    u16 target = (skill * 5 + sum) * 2;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Merchant check: the party's best Intelligence and the best merchant's skill.
u32 Party::MerchantCheck() {
    u8 bestInt = 0;
    for (u8 i = 0; i < MAXPARTY; i++) {
        if (Members[i] && bestInt < CharStats::getModded(Members[i]->Stats, STAT_INT))
            bestInt = CharStats::getModded(Members[i]->Stats, STAT_INT);
    }
    u8 slot = GetMostSkilledMember(SKILL_Merchant);
    u8 skill = 0;
    if (slot != 0xFF) skill = Members[slot]->Skills->getModdedSkill(SKILL_Merchant);
    u16 target = bestInt * 3 + skill * 10;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Ranger check: 80 plus the best ranger's skill * 10.
u32 Party::RangerCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Ranger);
    u8 skill = 0;
    if (slot != 0xFF) skill = Members[slot]->Skills->getModdedSkill(SKILL_Ranger);
    u16 target = skill * 10 + 80;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Stealth check (always fails).
u32 Party::StealthCheck(void) { return 0; }

// A dialogue Thief check by the best thief.
u32 Party::ThiefCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Theif);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    u16 target = intel * 4 + member->Skills->getModdedSkill(SKILL_Theif) * 10;
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Warrior check by the best warrior: Intelligence, skill and Stamina.
u32 Party::WarriorCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Warrior);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    s32 skill = member->Skills->getModdedSkill(SKILL_Warrior);
    u16 target = intel + skill * 7 + CharStats::getModded(member->Stats, STAT_STAM);
    return gSkillCheck(RollD(1, 100) - target);
}

// A dialogue Wizard check by the best wizard.
u32 Party::WizardCheck() {
    u8 slot = GetMostSkilledMember(SKILL_Wizard);
    if (slot == 0xFF) return 0;
    CharSheet* member = Members[slot];
    s32 intel = CharStats::getModded(member->Stats, STAT_INT);
    u16 target = (member->Skills->getModdedSkill(SKILL_Wizard) * 5 + intel) * 2;
    return gSkillCheck(RollD(1, 100) - target);
}

// How many wandering monsters the party meets: `count`, changed up or down at
// random by a part of itself that shrinks with the skill of the party's best
// ranger (or warrior); from 1 to 12.
u8 Party::SetWandererVal(u8 count) {
    u8 level = 0;
    u8 slot = GetMostSkilledMember(SKILL_Ranger);
    if (slot == 0xFF) {
        slot = GetMostSkilledMember(SKILL_Warrior);
        if (slot != 0xFF) level = GetMemberWarriorIntStam(slot);
        else if (Members[0]) level = GetMemberRangerIntStam(0);
    } else level = GetMemberRangerIntStam(slot);
    float sign = (rand_range(0, 10) & 1) ? 1.0f : -1.0f;
    float change[] = {1.0f, 0.5f, 0.25f, 0.0f};   // by the leader's skill level
    STACK_PAD(change);
    u32 index = level;
    if (index > 3) index = 3;
    u32 result IN_REG("$3") = count + (u32)(sign * change[index] * count);   // the ROM keeps it in $v1 (pintest)
    if ((u8)result == 0) result = 1;
    if ((u8)result > 12) result = 12;
    return result;
}

// Craft armor `armor` from `material` with member `slot` (an armor crafting
// check that must reach `need`). The material is used up either way. Returns
// true if the armor was made.
u8 Party::CraftArmor(char slot, ItemID armor, ItemID material, u8 need) {
    WidgetInvShop* invMenu = PauseSub->dollmenu->lists->invMenu;
    u8 result = ArmorCraftCheck(slot);
    if (Inventory->GetItemIndex(material) == -1) return false;
    Inventory->TakeItem(material, 1);
    invMenu->SetHighlight(material, 1, 0xFF);
    u8 crafted = false;
    if (result >= need) {
        Inventory->AddItem(armor, 1);
        crafted = true;
        invMenu->AddItem(armor, 1, 0xFF, FILENAME, 4406);
    }
    invMenu->SortB();
    invMenu->Tick();
    invMenu->scrollMenu->Update();
    return crafted;
}


// Take off the item with ID `id` from member `slot` (weapon, armor, shield or
// gear). Returns true if it was worn.
u8 Party::UnequipMemberItemOfID(s32 slot, ItemID id) {
    CharSheet* chara = Members[slot];
    if (!chara) return false;
    if (chara->weapons && chara->weapons->base.id == id) {
        Entity::UnequipWeapons(chara);
        return true;
    }
    if (chara->armor[0] && chara->armor[0]->base.id == id) {
        Entity::RemoveArmor(chara);
        return true;
    }
    if (chara->armor[1] && chara->armor[1]->base.id == id) {
        Entity::RemoveShield(chara);
        return true;
    }
    CharGear* gear = chara->pItemList;
    for (u32 i = 0; i < gear->maxItems; i++) {   // PORT (U13, A-01): every slot
        if (gear->pItem[i] && gear->pItem[i]->base.id == id) {
            Entity::UnequipGear(chara, i);
            return true;
        }
    }
    return false;
}

// Take item `id` away from the party (dialogue): from the inventory, or else
// from whoever wears it. Returns true if the party had it.
u8 Party::TakeItem(ItemID id) {
    if (Inventory->HasItem(id)) {
        Inventory->TakeItem(id, 1);
        return true;
    }
    for (u32 i = 0; i < MAXPARTY; i++) {
        if (UnequipMemberItemOfID(i, id)) return true;
    }
    return false;
}

// Is *`x` item `id`? (False for NULL; unused.)
u8 IsItemID(u16* x, u16 id) {
    if (!x) return false;
    return *x == id;
}

// Does member `slot` wear item `id`?
u8 Party::HasItemEquipped(s32 slot, ItemID id) {
    if (Members[slot] == NULL) return false;
    return Entity::HasItemEquipped(Members[slot], id) != NULL;
}

// Does the party have item `id` (in the inventory or worn)?
u8 Party::hasItem(ItemID id) {
    if (Inventory->HasItem(id)) return true;
    for (u32 i = 0; i < MAXPARTY; i++) {
        if (HasItemEquipped(i, id)) return true;
    }
    return false;
}

// Equip gear `item` from the inventory on member `chara` if it wears fewer
// than `max` pieces of that type (rings, ...). Returns 0, or an error number.
u8 Party::GetEquipError3(u8 slot, ItemInstance* item, CharSheet* chara, u8 max, ItemID* oId) {
    ItemID id = item->id;
    u8 error = GetEquipError2(Entity::GearMinStatCheck(chara, id));
    if (error) return error;
    u32 i = 0;
    u32 worn = 0;
    CharGear* gear = chara->pItemList;
    u8 type = ITEMIDTYPE(id);   // a byte (found by the permuter)
    for (; i < gear->maxItems; i++) {   // PORT (U13, sweep 3 A-01): every slot (a gap hid the last piece)
        if (gear->pItem[i] && ITEMIDTYPE(gear->pItem[i]->base.id) == type) worn++;
    }
    if (worn >= max) return 1;
    StatMod* mod = CreateStatMod(item->statMod);
    s8 charges = item->spellCharge ? item->spellCharge->Charges : -1;
    if (!Inventory->TakeItemAt(item)) {   // PORT (K10a): the selected one
        if (mod) HFREE(mod, 5540);
        return 1;
    }
    EquipGearWithCharges(this, chara, id, mod, charges);
    return 0;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/gameclasses_Party.inc"
