// =============================================================================
// Menus: WidgetTrainShop, the base of the trainer and shop lists
//
// A scrolling list with an optional title and up/down arrows. The trainer
// (skills, spells, stats) and the shops derive from it. SetHighlight moves the
// highlight to the entry with a given id and greys the list out when there is
// none.
//
// Used by: the party menu's lists (DollMenuLists), the trainer and the shops.
//
// ROM: 0x31200-0x31630 (Rev 1), the second original file of the yaml piece
// widget/DollMenu (now its own piece, widget/TrainShop).
// =============================================================================
// BUILD: widget/TrainShop 31200   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetScrollArrows.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/Utilities.h"

// An empty list; the subclass fills it.
WidgetTrainShop::WidgetTrainShop(u8 unused) : WidgetMenu() {
    this->TitleWidget = NULL;
    this->scrollMenu = NULL;
    this->arrows = NULL;
    this->partyPicker = 0;
}

// Highlight the entry whose id (varU16) is `id`; grey the list out if there is none.
BaseWidget* WidgetTrainShop::SetHighlight(u16 id) {
    WSMSub* sub = (WSMSub*)this->scrollMenu->substruct;
    BaseWidget* found = NULL;
    u16 i = 0;   // (set here and again in the loop: written this way to match the original)
    for (i = 0; i < sub->numChoices; i++) {
        if (sub->items[i]->varU16 == id) {
            found = sub->items[i];
            sub->highlight = i;
            break;
        }
    }
    if (found) Utilities::SetScrollMenuColors(this->scrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
    else Utilities::SetScrollMenuColors(this->scrollMenu, COLOR_RED1, COLOR_RED1, 1);
    return found;
}

// Up: move in the list.
BaseWidget* WidgetTrainShop::UpFunc() {
    return this->scrollMenu->UpFunc();
}

// Down: move in the list.
BaseWidget* WidgetTrainShop::DownFunc() {
    return this->scrollMenu->DownFunc();
}

// Keep the list, title and arrows where this widget is, then run them.
u8 WidgetTrainShop::Tick() {
    this->scrollMenu->SetCoords(this->posX, this->posY);
    this->scrollMenu->SetColor(this->col.R, this->col.G, this->col.B, this->col.A);
    this->scrollMenu->boundX0 = this->boundX0;
    this->scrollMenu->boundY0 = this->boundY0;
    this->scrollMenu->boundY1 = this->boundY1;
    this->scrollMenu->boundX1 = this->boundX1;
    BaseWidget* title = this->TitleWidget;
    if (title) {
        title->boundX0 = this->boundX0 + 10;
        title->boundX1 = this->boundX1;
        this->TitleWidget->posX = this->posX - ((title->GetWidth() >> 1) - 70);
    }
    if (this->arrows) {
        BaseWidget** arrowPair = (BaseWidget**)this->arrows->substruct;
        BaseWidget* up = arrowPair[0];
        BaseWidget* down = arrowPair[1];
        up->SetCoords(this->scrollMenu->posX + 15, this->scrollMenu->posY - 13);
        up->boundX0 = this->boundX0;
        up->boundX1 = this->boundX1;
        down->SetCoords(this->scrollMenu->posX + (u16)(this->scrollMenu->boundX1 - this->scrollMenu->boundX0) - 15,
                        this->scrollMenu->posY - 13);
        down->boundX0 = this->boundX0;
        down->boundX1 = this->boundX1;
    }
    return TickChildren();
}

// Add up/down arrows to the list.
void WidgetTrainShop::SetArrows() {
    if (this->scrollMenu) {
        WidgetBorg8* up = WidgetB8(BORG8_ScrollBarArrowUp);
        WidgetBorg8* down = WidgetB8(BORG8_ScrollBarArrowDown);
        this->arrows = new WidgetScrollArrows(this->scrollMenu, up, down, 0);
        this->arrows->SetColor(COLOR_WHITE);
        this->scrollMenu->Link(this->arrows);
    }
}

// (The destructor and GetNumber are the compiler-made / inline ones from the class.)
