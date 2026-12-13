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
#include "ui/widgets/WidgetClipText.h"
#include "ui/font.h"
#include "port/port_log.h"
#include "port/inv_sections.h"   // PORT (U98d)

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
    PortTabsPlace();   // PORT (U98d): the tabs follow the list as it slides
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

// PORT (U98d-f, U100, U101b; moved here from InvShop.cpp for U102's skill lists): a list's section tabs.
// (U101b) a text's width at `scale`, as the font measures it (each letter's width rounded down, as it draws them)
static int PortTextW(const char* text, float scale) {
    return Font::GetWidthScaled(gGlobals.scene.font, text, scale);
}
#define PORT_TABS_GAP 5
#define PORT_TABS_HINT "(\x83)"        // (U98f, Jeremy's report 2026-12-03-195456: "the 'Y' could be a little bigger ...
#define PORT_TABS_HINT_SCALE 0.82f    // with (Y)": the button in brackets, bigger than the tabs; 0.95 until 2026-12-12)

// PORT (U98d, Q89): the tabs' look: the shown section in the title's red, the others in the page's brown, faded;
// their scale and places (in the lists' narrow font, as drawn) so the row fits the list's width, centred under the
// page's area at kTabsY (just over the title's upper line: the HitPoints, Level and Gold block ends above it)
// (U100) The tabs and the (Y) before them: `count` of the sections from ALL, centred at posX + `cx`, at `y`.
void WidgetTrainShop::PortMakeTabs(u8 count, s16 cx, s16 y, const char* const* labels) {
    static const char* const kTabs[PORT_INV_SECTIONS] = {"ALL", "WEAPONS", "ARMOR", "ITEMS", "KEY"};
    if (!labels) labels = kTabs;
    this->portTabsCount = count;
    this->portTabsCX = cx;
    this->portTabsY = y;
    this->portTabsHint = WClipTXTSafe((char*)PORT_TABS_HINT);
    this->portTabsHint->boundX1 = SCREEN_WIDTH;
    this->Link(this->portTabsHint);
    for (u8 s = 0; s < count; s++) {
        this->portTabs[s] = WClipTXTSafe((char*)labels[s]);
        this->portTabs[s]->boundX1 = SCREEN_WIDTH;
        this->Link(this->portTabs[s]);
    }
    PortTabsLook();
}
void WidgetTrainShop::PortTabsLook() {
    if (!this->portTabs[0]) return;
    SlimFont;
    float scale = 0.7f;   // (2026-12-12, Jeremy: 0.75 and the 0.95 (Y) touched the Gold line and the rule under it)
    int total = 0;
    for (int pass = 0; pass < 20; pass++) {   // (U101b: in steps of 0.02: the font's scaled widths don't shrink evenly)
        total = this->portTabsHint ? PortTextW(PORT_TABS_HINT, PORT_TABS_HINT_SCALE) +
                                     PORT_TABS_GAP : 0;
        for (u8 s = 0; s < this->portTabsCount; s++)
            total += PortTextW(Utilities::GetWidgetText(this->portTabs[s]), scale) +
                     (s ? PORT_TABS_GAP : 0);
        if (total <= this->portTabsMaxW) break;
        scale -= 0.02f;   // (narrower: the row's width at most portTabsMaxW)
    }
    NormalFont;
    if (this->portTabsWidth != (s16)total) Port_Log("inventory tabs (%d): %d wide at %.2f", this->portTabsCount, total, scale);
    this->portTabsWidth = (s16)total;
    this->portTabsScale = scale;
    if (this->portTabsHint) {
        WidgetSubstruct_ClipText* t = (WidgetSubstruct_ClipText*)this->portTabsHint->substruct;
        t->scale.x = t->scale.y = PORT_TABS_HINT_SCALE;
        this->portTabsHint->SetColor(127, 71, 61, 255);
    }
    for (u8 s = 0; s < this->portTabsCount; s++) {
        WidgetSubstruct_ClipText* t = (WidgetSubstruct_ClipText*)this->portTabs[s]->substruct;
        t->scale.x = t->scale.y = scale;
        if (s == this->portSection) this->portTabs[s]->SetColor(130, 40, 30, 255);
        else this->portTabs[s]->SetColor(127, 71, 61, 150);
    }
}
void WidgetTrainShop::PortTabsPlace() {
    if (!this->portTabs[0]) return;
    s16 x = this->posX + this->portTabsCX - this->portTabsWidth / 2;   // (centred: the inventory's on its title)
    if (x < this->posX + this->portTabsLeft) x = this->posX + this->portTabsLeft;   // (U101b)
    SlimFont;
    if (this->portTabsHint) {   // (U98e) the C-up button first
        this->portTabsHint->SetCoords(x, this->portTabsY - 1);   // (bigger: 1 higher, its middle on the row's)
        this->portTabsHint->boundX0 = this->boundX0;
        this->portTabsHint->boundX1 = this->boundX1;
        x += PortTextW(PORT_TABS_HINT, PORT_TABS_HINT_SCALE) + PORT_TABS_GAP;
    }
    for (u8 s = 0; s < this->portTabsCount; s++) {
        this->portTabs[s]->SetCoords(x, this->portTabsY);
        this->portTabs[s]->boundX0 = this->boundX0;
        this->portTabs[s]->boundX1 = this->boundX1;
        x += PortTextW(Utilities::GetWidgetText(this->portTabs[s]), this->portTabsScale) +
             PORT_TABS_GAP;
    }
    NormalFont;
}
// The section shown (Y, a tab clicked): the list's own rows for it (PortSectionChanged), the tabs lit.
void WidgetTrainShop::PortSetSection(u8 section) {
    if (section >= this->portTabsCount || section == this->portSection) return;
    this->portSection = section;
    PortSectionChanged();
    PortTabsLook();
    PortTabsPlace();
}
