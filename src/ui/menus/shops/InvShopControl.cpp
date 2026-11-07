// =============================================================================
// Menus: the inventory list's buttons (WidgetInvShop control)
//
// A on an entry: a carried item is taken off (back into the inventory); an
// inventory item is used (potions, scrolls) or equipped by the chosen party
// member, and what they had in that slot goes back into the inventory. In
// combat only the member whose turn it is may change equipment, and potions
// are used from the combat menu instead. C-down shows the item's details.
//
// Used by: WidgetInvShop (its virtual button functions).
//
// ROM: 0x36AD0-0x37490 (Rev 1), yaml piece widget/InvShopControl (the second
// original file in what was unk_35980).
// =============================================================================
// BUILD: widget/InvShopControl 36ad0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/ItemDetails.h"
#include "ui/widgets/textPopup.h"
#include "ui/widgets/handler.h"
#include "gameclasses/IInventory.h"
#include "combat/CombatStruct.h"
#include "gameclasses/party.h"
#include "gameclasses/entity.h"
#include "gameclasses/itemInstances.h"
#include "data/weapondb.h"
#include "engine/heapN64.h"
#include "lib/stringN64.h"
#include "port/gear_compare.h"   // PORT (Q35)

#define FILENAME "./menus/submenuinventorycontroller.cpp"
#define COMBAT_POTION_MAX 3        // potion indices above this can't be drunk in combat

// PORT (U14, sweep 4 C4-03): since K10a a used wand or scroll keeps its own slot, so two rows can show one item;
// the ROM looked the slot up by the item's ID (the first stack), so picking the second row used the first. Each row
// knows its slot (varU8, set when the list is built): use it while it still holds that item.
static s32 PortRowSlot(BaseWidget* entry, IInventory* inv, u16 id) {
    s32 slot = entry->varU8;
    Inventory_item* at = slot < inv->GetMaxQuantity() ? inv->GetItemEntry(slot) : NULL;
    if (at && at->base.id == id) return slot;
    return inv->GetItemIndex(id);
}
static u16 PortRowGearSlot(BaseWidget* entry, u16 member, u16 id) {
    CharGear* gear = PARTY->Members[member]->pItemList;
    u8 slot = entry->varU8;
    if (slot < gear->maxItems && gear->pItem[slot] && gear->pItem[slot]->base.id == id) return slot;
    return gear->GetSlotByID(id);
}

// A: take off, use or equip the highlighted item.
BaseWidget* WidgetInvShop::AFunc() {
    BaseWidget* entry = this->scrollMenu->AFunc();
    if (entry == NULL) return NULL;
    if (UINT_800ed580) return NULL;
    UINT_800ed580 = true;
    BaseWidget* owner = entry->AFunc();   // the carrier's portrait (NULL: in the inventory)
    CharSheet* member = PARTY->Members[this->partyPicker];
    if (CombatPauseState) {
        // in combat only the member whose turn it is may change equipment
        u8 turn = gCombatP->current_Ent->index;
        if (owner == NULL) {
            if (gPartyPicker != turn) {
                ErrPopup(Cstring(CombatEquipPrompt));
                return NULL;
            }
        } else if (owner->varU16 != turn) {
            ErrPopup(Cstring(CombatUnequipPrompt));
            return NULL;
        }
    }
    ItemInstance* item = (ItemInstance*)entry->ZFunc();
    u16 id = entry->varU16;
    if (owner) {
        // take it off: back into the inventory
        u16 type = ITEMIDTYPE(item->id);
        if (type == DB_WEAPON) {
            CharSheet* holder = PARTY->Members[owner->varU16];
            if (holder && entityList[EntInd_Niesen] + (DB_ENTITY << 8) == holder->ID) {   // Niesen keeps the Archmage Staff
                Gsprintf(Cstring(XPowerfulMagic), gWeaponsDB->weapons[WeaponInd_ArchmageStaff].name, holder->name);
                ErrPopup(gGlobals.text);
                return NULL;
            }
            if (!PARTY->RemoveWeaponsFrom(owner->varU16)) {
                AddItem(id, 1, 0xFF, FILENAME, 123);
                TakeItem(1);
                SortB();
            }
        } else if (type == DB_ARMOR) {
            if (!PARTY->RemoveArmorFrom(owner->varU16)) {
                AddItem(id, 1, 0xFF, FILENAME, 133);
                TakeItem(1);
                SortB();
            }
        } else if (type == DB_SHIELD) {
            if (!PARTY->RemoveShieldFrom(owner->varU16)) {
                AddItem(id, 1, 0xFF, FILENAME, 143);
                TakeItem(1);
                SortB();
            }
        } else if (!PARTY->RemoveGearFrom(owner->varU16, PortRowGearSlot(entry, owner->varU16, id))) {
            AddItem(id, 1, 0xFF, FILENAME, 159);
            TakeItem(1);
            SortB();
        }
    } else {
        s32 slot = PortRowSlot(entry, this->inventory, id);   // PORT (U14, C4-03): the picked row's own slot
        if (item) {
            if (ITEMIDTYPE(item->id) == DB_POTION) {
                if (gGlobals.combatBytes[0] == CombatState_14) {
                    // in combat: from the combat menu, and only some potions
                    if (GETINDEX(item->id) > COMBAT_POTION_MAX) {
                        TextPopup_New(Cstring(CombatPotionPrompt), 200, 64, COLOR_WHITE, COLOR_DARKGRAY_T, true);
                        return NULL;
                    }
                    Party* party = PARTY;
                    CharSheet* chara = party->Members[this->partyPicker];
                    u8 err = party->CombatItemCheck1(chara, this->partyPicker, item->id, NULL, 0);
                    if (err) {
                        ErrPopup(equip_error_labels[err]);
                        return NULL;
                    }
                    goto refresh;
                }
                if (!Entity::UsePotion(member, slot, item->id, gGlobals.text)) {   // (the potion number is the low byte of the id)
                    ErrPopup(gGlobals.text);
                    return NULL;
                }
                TakeItem(1);
                goto refresh;
            }
            if (ITEMIDTYPE(item->id) == DB_SCROLL && gGlobals.combatBytes[0] != CombatState_14) {
                if (PARTY->GetEquipError(this->partyPicker, slot, NULL)) goto refresh;
                TakeItem(1);
                goto refresh;
            }
        }
        // equip it; what was in that slot goes back into the inventory
        ItemID replaced = 0;
        WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
        u8 err = PARTY->GetEquipError(this->partyPicker, slot, &replaced);
        if (err) {
            ErrPopup(equip_error_labels[err]);
            return NULL;
        }
        u16 pos = ((WSMSub*)this->scrollMenu->substruct)->highlight;
        TakeItem(1);
        if (replaced) {
            AddItem(replaced, 1, 0xFF, FILENAME, 233);
            SetHighlight(replaced, 1, this->partyPicker);
        }
        AddItem(id, 1, this->partyPicker, FILENAME, 240);
        SortB();
        // keep the highlight on the same row (or on the next one if that is
        // the item just equipped)
        if (pos < sub->numChoices - 1) {
            BaseWidget* next = sub->items[pos + 1];
            if (next && next->varU16 == id) pos++;
        }
        sub->highlight = pos;
    }
refresh:
    this->Tick();
    this->scrollMenu->Update();
    this->dollMenu->GetSlotIcons(member);
    pause_Substruct* pause = PauseSub;
    pause->dollmenu->charStats_widget->Update(member);
    pause->dollmenu->lists->UpdateMenus(this->partyPicker);
    return NULL;
}

// C-down: show the highlighted item's details (not for key items and maps).
BaseWidget* WidgetInvShop::CDownFunc() {
    WidgetItemDetail* detail;
    // (the pads: the original compiler gave each local struct a 64-byte stack slot)
    WeaponInstance weapon;
    ArmorInstance armor;
    GearInstance gear;
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    BaseWidget* entry = sub->items[sub->highlight];
    if (entry == NULL) return NULL;
    ItemInstance* item = (ItemInstance*)entry->ZFunc();
    if (ITEMIDTYPE(item->id) == DB_KEYITEM) return NULL;
    if (ItemIsMap(item->id)) return NULL;
    BaseWidget* portOwner = entry->AFunc();   // PORT (Q35): the row's owner (its portrait), for GEAR COMPARE
    gPortGearOwner = portOwner ? (u8)portOwner->varU16 : 0xFF;
    // a temporary copy with the item's own bonus and charges
    u32 type = ITEMIDTYPE(item->id);
    // written this way to match the original: the weapon, misc and key-item tests all compare the
    // type as a u16 (one masked copy shared by three tests, so GCC keeps the ROM's 16-bit mask)
    if ((u16)type == DB_WEAPON) {
        createTempWeapon(&weapon, item->id);
        if (weapon.base.statMod) {
            HFREE(weapon.base.statMod, 308);
            weapon.base.statMod = item->statMod;
        }
        if (weapon.base.spellCharge) weapon.base.spellCharge->Charges = item->spellCharge->Charges;
        detail = new WidgetItemDetail(&weapon);
        weapon.base.statMod = NULL;
        passto_clear_weapon_effects(&weapon);
    } else if (type - DB_ARMOR < 2) {   // armor or shield
        make_temp_armor_3(&armor, item->id);
        if (armor.base.statMod) HFREE(armor.base.statMod, 329);
        armor.base.statMod = item->statMod;
        if (armor.base.spellCharge) armor.base.spellCharge->Charges = item->spellCharge->Charges;
        detail = new WidgetItemDetail(&armor);
        armor.base.statMod = NULL;
        ArmorInstance_ClearEffect(&armor);
    } else if (type - DB_POTION >= 2 && (u16)type != DB_MISC && (u16)type != DB_KEYITEM) {   // other gear
        make_temp_item(&gear, item->id);
        if (gear.base.statMod) {
            HFREE(gear.base.statMod, 359);
            gear.base.statMod = item->statMod;
        }
        if (gear.base.spellCharge) gear.base.spellCharge->Charges = item->spellCharge->Charges;
        detail = new WidgetItemDetail(&gear);
        gear.base.statMod = NULL;
        clear_weapon_effects((WeaponInstance*)&gear);
    } else {   // potions, scrolls and other items: just their description
        detail = new WidgetItemDetail(item);
    }
    gPortGearOwner = 0xFF;   // PORT (Q35)
    if (detail) WHANDLE->AddWidget(detail);
    return NULL;
}
