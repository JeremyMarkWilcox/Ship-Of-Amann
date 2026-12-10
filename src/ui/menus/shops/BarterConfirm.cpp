// =============================================================================
// Menus: "sell or drop how many?" (DollBarterConfirm)
//
// The box that opens when the party sells an item at a shop (salePrice: the
// gold per item) or drops one (salePrice 0): the question, then "no", and
// either "yes" (a single item) or "1 / 5 / 10 / 20 of them" (as far as the
// party has that many) and "all of them". A takes that many out of the
// inventory and pays for them.
//
// Used by: the barter screen and the party menu's inventory.
//
// ROM: 0x3CF30-0x3D620 (Rev 1), yaml piece unk_3cf30.
// =============================================================================
// BUILD: unk_3cf30 3cf30   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/DollMenu.h"
#include "ui/widgets/WidgetBarter.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "gameclasses/PartyInventory.h"
#include "game/title/titleScreen.h"
#include "gameclasses/party.h"
#include "lib/stringN64.h"

#define BOX_X 80                   // the box's left edge and text
#define BOX_RIGHT 240
#define BOX_HEIGHT_AREA 240        // the box is centred in this height

// PORT (U107, sweep 5 S5-B1; Jeremy 2026-12-09: "def a bug"): since K10a a used wand or scroll keeps its own slot, so
// two rows can show one item. The ROM looked the item up by its ID (GetItemIndex, TakeItem, SetHighlight: the first
// stack), so selling or dropping either of two Wall of Bones wands took the first one. U14 (C4-03) fixed using and
// equipping the same way: each row knows its slot (varU8, set when the list is built); used while it still holds the
// item.
static s32 PortRowSlot(BaseWidget* entry, u16 id) {
    s32 slot = entry ? entry->varU8 : -1;
    Inventory_item* at = slot >= 0 && slot < PARTY->Inventory->GetMaxQuantity() ? PARTY->Inventory->GetItemEntry(slot)
                                                                                 : NULL;
    if (at && at->base.id == id) return slot;
    return PARTY->Inventory->GetItemIndex(id);
}
// The party page's row of that slot: highlighted and `quantity` taken off it, as SetHighlight(id, quantity, 0xFF) does
// with the item's first row; false when no row holds that slot.
static bool PortTakeRowOfSlot(WidgetInvShop* list, u16 id, u8 slot, u8 quantity) {
    WSMSub* sub = (WSMSub*)list->scrollMenu->substruct;
    for (u16 i = list->inventorySize; i < sub->numChoices; i++) {
        BaseWidget* entry = sub->items[i];
        if (entry && entry->varU16 == id && entry->varU8 == slot && !entry->AFunc()) {
            sub->highlight = i;
            list->TakeItem(quantity);
            return true;
        }
    }
    return false;
}

// Nothing of its own to free (the base class frees the children).
DollBarterConfirm::~DollBarterConfirm() {}

// The box for the highlighted entry of shop (sellPrice 0: dropping).
DollBarterConfirm::DollBarterConfirm(WidgetInvShop* shop, u32 sellPrice) : WidgetMenu() {
    char buff[256];
    WidgetClipText* entry;
    this->currShop = shop;
    this->salePrice = sellPrice;
    ItemInstance* item = (ItemInstance*)shop->scrollMenu->AFunc()->ZFunc();
    this->varU16 = item->id;
    this->varU8 = PortRowSlot(shop->scrollMenu->AFunc(), this->varU16);   // PORT (U107, S5-B1): the picked row's slot
    this->quant = PARTY->Inventory->GetItemQuantity(this->varU8);
    if (this->salePrice) sprintf(buff, Cstring(SellYForX), this->salePrice, item->name);
    else sprintf(buff, Cstring(DropXConfirm), item->name);
    WidgetClipText* question = WClipTXT(buff);
    Utilities::SetTextWidgetBoundsX(question, BOX_X, BOX_RIGHT);
    this->scroll = new WidgetScrollMenu(6);
    this->scroll->SetColor(COLOR_TAN);
    // "no" first
    if (this->salePrice) sprintf(buff, Cstring(SellNo));
    else sprintf(buff, Cstring(DropNo));
    entry = WClipTXT(buff);
    this->scroll->Append(entry);
    entry->varU8 = 0;
    if (this->quant == 1) {
        if (this->salePrice) N64strcpy(buff, Cstring(SellYes));
        else N64strcpy(buff, Cstring(DropYes));
        entry = WClipTXT(buff);
        this->scroll->Append(entry);
        entry->varU8 = 1;
    } else {
        // some, as far as the party has more than that, then all
        u8 bundles[] = {1, 5, 10, 20, 0};
        for (u8 i = 0; bundles[i] != 0 && bundles[i] < this->quant; i++) {
            if (this->salePrice) sprintf(buff, Cstring(SellXMany), bundles[i]);
            else sprintf(buff, Cstring(DropXMany), bundles[i]);
            entry = WClipTXT(buff);
            this->scroll->Append(entry);
            entry->varU8 = bundles[i];
        }
        if (this->salePrice) N64strcpy(buff, Cstring(SellAll));
        else N64strcpy(buff, Cstring(DropAll));
        entry = WClipTXT(buff);
        this->scroll->Append(entry);
        entry->varU8 = this->quant;
    }
    this->scroll->Tick();
    // centre the box
    u16 questionH = question->GetHeight();
    u16 height = questionH + (u16)(this->scroll->GetHeight() + 8);
    u16 y = (BOX_HEIGHT_AREA - height) / 2;
    this->bg = IntroMenu_ShadowBG(BOX_X, y - 4, BOX_RIGHT, y + height + 4);
    question->SetCoords(BOX_X, y);
    this->scroll->SetCoords(BOX_X, y + question->GetHeight() + 8);
    this->Link(this->bg);
    this->Link(question);
    this->Link(this->scroll);
}

// Draws the children.
Gfx* DollBarterConfirm::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    RENDERCHILDREN();
}

// Runs the children.
u8 DollBarterConfirm::Tick() {
    return TickChildren();
}

// Up: move in the choices.
BaseWidget* DollBarterConfirm::UpFunc() {
    return this->scroll->UpFunc();
}

// Down: move in the choices.
BaseWidget* DollBarterConfirm::DownFunc() {
    return this->scroll->DownFunc();
}

// A: sell/drop the chosen number (0: "no"), then close.
BaseWidget* DollBarterConfirm::AFunc() {
    pause_Substruct* pause = PauseSub;
    BaseWidget* w = this->scroll->AFunc();
    if (w->varU8) {
        // PORT (U107, S5-B1): from the picked row's slot (the ROM: TakeItem(id), the first stack), and that row off the
        // party page's list (the ROM: SetHighlight(id): the item's first row)
        Inventory_item* at = this->varU8 < PARTY->Inventory->GetMaxQuantity() ? PARTY->Inventory->GetItemEntry(this->varU8)
                                                                              : NULL;
        if (at && at->base.id == this->varU16) PARTY->Inventory->IncItemQuantity(this->varU8, -(s32)w->varU8);
        else PARTY->Inventory->TakeItem(this->varU16, w->varU8);
        PARTY->Gold += this->salePrice * w->varU8;
        if (!PortTakeRowOfSlot(pause->dollmenu->lists->invMenu, this->varU16, this->varU8, w->varU8))
            pause->dollmenu->lists->invMenu->SetHighlight(this->varU16, w->varU8, 0xFF);
        pause->dollmenu->lists->invMenu->Tick();
        pause->dollmenu->lists->invMenu->scrollMenu->Update();
    }
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->GoldText), "%d", PARTY->Gold);
    pause->dollmenu->barter_widget->m80044a94();
    pause->dollmenu->barter_widget->UpdateGoldText();
    this->SetState(WidgetS_Closing);
    return NULL;
}

// The widget kind for the handler: a plain menu part.
u32 DollBarterConfirm::GetNumber() {
    return WidgetN_Other;
}
