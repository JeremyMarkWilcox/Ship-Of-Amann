// =============================================================================
// Menus: the party menu's equipment doll (DollEquipmentMenu)
//
// The 15 small slot icons around the character in the party menu: weapon,
// gloves, rings, helmet, amulet, cloak, chest armour, belt, boots, shield,
// wand and three scrolls. An empty slot shows its outline picture; an
// equipped one shows the item's own icon. When the gear changes, the old icon
// fades out and the new one fades in.
//
// Used by: WidgetDollMenu (the party menu) and the inventory lists.
//
// ROM: 0x3ED50-0x3F470 (Rev 1), yaml piece widget/DollEquipMenu.
// =============================================================================
// BUILD: widget/DollEquipMenu 3ed50   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/PauseWidget.h"
#include "combat/CombatStruct.h"
#include "combat/CombatEntity.h"
#include "ui/GuiAnimation.h"
#include "ui/menuImages.h"
#include "gameclasses/entity.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

#define SLOT_COUNT 15
#define SLOT_SIZE 16               // each icon is 16x16
#define FADE_TIME 15

// The picture of each empty slot, in slot order (data; see
// src/pending_globals/DollEquipMenu.cpp).
extern u32 gItemSlotBorg8Indecies[SLOT_COUNT];

// Builds the 15 slot icons (all empty) and then shows chara's gear.
DollEquipmentMenu::DollEquipmentMenu(CharSheet* chara) : WidgetMenu(), aniManage(30) {
    CLEAR(&this->icons);
    CLEAR(&this->icon_item_ids);
    u32 i = 0;
    WidgetBorg8** icon = this->icons;
    u32* emptyIcon = gItemSlotBorg8Indecies;
    for (; i < SLOT_COUNT; i++) {
        WidgetBorg8* w = WidgetB8(*emptyIcon++);
        SetSlotCoords(i, w);
        this->Link(w);
        *icon++ = w;
    }
    GetSlotIcons(chara);
}

// Nothing of its own to free (the base class frees the children).
DollEquipmentMenu::~DollEquipmentMenu() {}

// Updates every slot whose item has changed.
void DollEquipmentMenu::GetSlotIcons(CharSheet* chara) {
    for (u32 i = 0; i < SLOT_COUNT; i++) {
        ItemID id = GetEntityItemId(chara, i);
        if (this->icon_item_ids[i] != id) GetSlotIcon(i, id);
    }
}

// Runs the fades still going to their end.
static inline void FinishFades(GuiAnimationManager* fades) {
    if (fades->present) {
        fades->Tick(10000);
        fades->Tick(10);
        fades->Tick(10);
    }
}

// Shows item id (0: nothing) in slot: the old icon fades out, the new one in.
void DollEquipmentMenu::GetSlotIcon(u32 slot, ItemID id) {
    u32 iconIndex;
    if (this->icon_item_ids[slot] == id) return;
    FinishFades(&this->aniManage);
    if (this->icons[slot]) {
        GuiAnimator* fadeOut = new GuiAnimatorU8(&this->icons[slot]->col.A, 0, FADE_TIME, &double_array_0);
        this->aniManage.AddItem(new GuiAnimatorL(fadeOut, this->icons[slot]));
        this->icons[slot] = NULL;
    }
    this->icon_item_ids[slot] = id;
    if (id) GetItemImage(id, &iconIndex);
    else iconIndex = gItemSlotBorg8Indecies[slot];
    WidgetBorg8* w = WidgetB8(iconIndex);
    SetSlotCoords(slot, w);
    this->Link(w);
    w->col.A = 0;
    this->aniManage.AddItem(new GuiAnimatorU8(&w->col.A, 0xFF, FADE_TIME, &double_array_0));
    this->icons[slot] = w;
}

// The combat entity of chara, when a battle is on (else NULL).
CombatEntity* DollGetCombatEntity(CharSheet* chara) {
    if (!gCombatP) return NULL;
    // (Rev 1 keeps a list of entity pointers where the header has combatEnts)
    for (u32 i = 0; i < gCombatP->EntCount; i++) {
        CombatEntity* ent = ((CombatEntity**)&gCombatP->combatEnts)[i];
        if (ent && ent->charSheetP == chara) return ent;
    }
    return NULL;
}

// The item chara has in slot (0: none). In battle, a member about to throw a
// potion shows a fire flask in the weapon slot.
ItemID DollEquipmentMenu::GetEntityItemId(CharSheet* chara, u32 slot) {
    ItemID ret;
    CombatEntity* ent;
    switch (slot) {
        case 0:
            ret = chara->weapons ? chara->weapons->base.id : 0;
            if (CombatPauseState) {
                ent = DollGetCombatEntity(chara);
                if (ent && ent->AtkType == ATKT_Potion) ret = Potion_Fire;
            }
            break;
        case 6:
            ret = chara->armor[0] ? chara->armor[0]->base.id : 0;
            break;
        case 9:
            ret = chara->armor[1] ? chara->armor[1]->base.id : 0;
            break;
        case 1:
            ret = chara->pItemList->GetEquippedOfType(DB_GLOVE, 1);
            break;
        case 2:
            ret = chara->pItemList->GetEquippedOfType(DB_RING, 1);
            break;
        case 11:
            ret = chara->pItemList->GetEquippedOfType(DB_RING, 2);
            break;
        case 3:
            ret = chara->pItemList->GetEquippedOfType(DB_HELMET, 1);
            break;
        case 4:
            ret = chara->pItemList->GetEquippedOfType(DB_AMULET, 1);
            break;
        case 5:
            ret = chara->pItemList->GetEquippedOfType(DB_CLOAK, 1);
            break;
        case 7:
            ret = chara->pItemList->GetEquippedOfType(DB_BELT, 1);
            break;
        case 8:
            ret = chara->pItemList->GetEquippedOfType(DB_BOOTS, 1);
            break;
        case 10:
            ret = chara->pItemList->GetEquippedOfType(DB_WAND, 1);
            break;
        case 12:
            ret = chara->pItemList->GetEquippedOfType(DB_SCROLL, 1);
            break;
        case 13:
            ret = chara->pItemList->GetEquippedOfType(DB_SCROLL, 2);
            break;
        case 14:
            ret = chara->pItemList->GetEquippedOfType(DB_SCROLL, 3);
            break;
        default:
            CRASH("DollEquipmentMenu::GetEntityItemId", "Invalid Equipment Slot.");
            return 0;
    }
    return ret;
}

// Puts icon w at slot's place on the doll.
void DollEquipmentMenu::SetSlotCoords(u32 slot, BaseWidget* w) {
    u32 x, y;
    switch (slot) {
        case 0:  x = 28;  y = 119; break;   // weapon
        case 1:  x = 28;  y = 138; break;   // gloves
        case 2:  x = 28;  y = 157; break;   // ring 1
        case 3:  x = 58;  y = 74;  break;   // helmet
        case 4:  x = 58;  y = 96;  break;   // amulet
        case 5:  x = 48;  y = 115; break;   // cloak
        case 6:  x = 68;  y = 115; break;   // chest armour
        case 7:  x = 58;  y = 134; break;   // belt
        case 8:  x = 58;  y = 192; break;   // boots
        case 9:  x = 88;  y = 119; break;   // shield
        case 10: x = 88;  y = 138; break;   // wand
        case 11: x = 88;  y = 157; break;   // ring 2
        case 12: x = 108; y = 119; break;   // scrolls
        case 13: x = 108; y = 138; break;
        case 14: x = 108; y = 157; break;
        default: return;
    }
    w->SetWidth(SLOT_SIZE);
    w->SetHeight(SLOT_SIZE);
    w->SetCoords(x, y);
}

// Runs the fades, then the icons.
u8 DollEquipmentMenu::Tick() {
    this->aniManage.Tick(1);
    return TickChildren();
}

// Whether fades are still running.
u32 DollEquipmentMenu::unkGetter() {
    return this->aniManage.present;
}
