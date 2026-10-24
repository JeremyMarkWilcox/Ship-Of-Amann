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
    this->varU8 = PARTY->Inventory->GetItemIndex(this->varU16);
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
        char bundlesPad[64 - 8];   // the original's 64-byte stack slot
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
        PARTY->Inventory->TakeItem(this->varU16, w->varU8);
        PARTY->Gold += this->salePrice * w->varU8;
        pause->dollmenu->lists->invMenu->SetHighlight(this->varU16, w->varU8, 0xFF);
        pause->dollmenu->lists->invMenu->Tick();
        pause->dollmenu->lists->invMenu->scrollMenu->Update();
    }
    sprintf(Utilities::GetWidgetText(pause->dollmenu->charStats_widget->GoldText), "%ld", PARTY->Gold);
    pause->dollmenu->barter_widget->m80044a94();
    pause->dollmenu->barter_widget->UpdateGoldText();
    this->SetState(WidgetS_Closing);
    return NULL;
}

// The widget kind for the handler: a plain menu part.
u32 DollBarterConfirm::GetNumber() {
    return WidgetN_Other;
}
