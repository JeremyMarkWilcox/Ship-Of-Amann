// =============================================================================
// Menus: one entry of the inventory list (SMIItem)
//
// A row of WidgetInvShop's list: the carrier's portrait (for carried items),
// the item's icon, the count (when there is one) and the name. The row hands
// out its parts through the button functions: AFunc gives the portrait (NULL
// for inventory items), BFunc the count text and ZFunc the item itself.
//
// Used by: WidgetInvShop (the party menu's inventory, the barter screen).
//
// ROM: 0x37490-0x37940 (Rev 1), yaml piece unk_37490.
// =============================================================================
// BUILD: unk_37490 37490   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/Utilities.h"
#include "ui/menuImages.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

#define ROW_HEIGHT 13
#define ICON_SIZE 12

// The row for an item; quantity 0: no count shown; owner 0xFF: not carried.
SMIItem::SMIItem(ItemInstance* item, u8 quantity, u8 owner) : BaseWidget() {
    char buff[64];
    u32 icon;
    this->item = item;
    this->quantity = quantity;
    this->userIndex = owner;
    this->userPortrait = NULL;
    this->ItemIcon = NULL;
    this->QuantityText = NULL;
    this->ItemName = NULL;
    this->nameX = 0;
    this->unkX = 0;
    if (item == NULL) {
        CRASH("SMIItem.cpp", "pObject is NULL");
        return;
    }
    GetItemImage(item->id, &icon);
    this->ItemIcon = WidgetB8(icon);
    this->ItemIcon->SetWidth(ICON_SIZE);
    this->ItemIcon->SetHeight(ICON_SIZE);
    this->Link(this->ItemIcon);
    if (this->userIndex != 0xFF) {
        this->userPortrait = WidgetB8PartyPort(this->userIndex);
        this->userPortrait->SetWidth(ICON_SIZE);
        this->userPortrait->SetHeight(ICON_SIZE);
        this->Link(this->userPortrait);
        this->userPortrait->varU16 = this->userIndex;
    }
    this->ItemName = WClipTXTSafe(this->item->name);
    this->ItemName->SetColor(COLOR_RED1);
    this->Link(this->ItemName);
    Utilities::SetTextWidgetBoundsX(this->ItemName, 0, 640);
    if (this->quantity) {
        sprintf(buff, "%d", this->quantity);
        this->QuantityText = WClipTXTSafe(buff);
        this->QuantityText->varU16 = this->quantity;
        this->QuantityText->SetColor(COLOR_RED1);
        this->Link(this->QuantityText);
    }
    this->varU16 = this->item->id;
}

// Nothing of its own to free (the base class frees the children).
SMIItem::~SMIItem() {}

// Drawn only while (partly) inside the list's bounds.
Gfx* SMIItem::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    Gfx* ret;
    if (this->posY < (s16)this->boundY1 && (s16)this->boundY0 < this->posY + 28)
        ret = RenderChildren(g, x0, y0, x1, y1);
    else ret = g;
    return ret;
}

// Lay out the parts: portrait, icon, count, then the name.
u8 SMIItem::Tick() {
    if (this->ItemName) {
        if (this->posY < (s16)this->boundY1 && (s16)this->boundY0 < this->posY + 28) {
            if (this->userPortrait) {
                this->userPortrait->SetCoords(this->posX, this->posY);
                this->userPortrait->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            }
            this->ItemIcon->SetCoords(this->posX + 13, this->posY);
            this->ItemIcon->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            if (this->QuantityText) {
                this->QuantityText->SetCoords(this->posX + 26, this->posY);
                this->QuantityText->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
            }
            u16 x = this->posX;
            this->unkX = this->posX + 140;
            if (this->QuantityText) this->nameX = x + 42;   // after the count
            else this->nameX = x + 30;
            this->ItemName->SetCoords(this->nameX, this->posY);
            this->ItemName->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
            this->ItemName->SetBounds(this->boundY0, this->boundX0, this->boundX1, this->boundY1);
        }
    }
    return TickChildren();
}

// As wide as its bounds.
u16 SMIItem::GetWidth() {
    return this->boundX1 - this->boundX0;
}

// One list row high.
u16 SMIItem::GetHeight() {
    return ROW_HEIGHT;
}

// The carrier's portrait (NULL: the item is in the inventory).
BaseWidget* SMIItem::AFunc() {
    return this->userPortrait;
}

// The count text.
BaseWidget* SMIItem::BFunc() {
    return this->QuantityText;
}

// The item itself (not a widget: WidgetInvShop casts it back).
BaseWidget* SMIItem::ZFunc() {
    return (BaseWidget*)this->item;
}

// The widget kind for the handler: a plain menu part.
u32 SMIItem::GetNumber() {
    return WidgetN_Other;
}
