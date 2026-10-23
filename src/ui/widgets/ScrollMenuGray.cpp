// =============================================================================
// UI widgets: WidgetScrollMenuGray, a scroll menu with grayed-out entries
//
// A WidgetScrollMenu whose entries can be marked as unavailable (the entry's
// varU8 is 1). Those entries are drawn in the gray colour and the highlight
// jumps over them when the player scrolls up or down.
// No menu in the game seems to use it.
//
// Used by: nothing found (WSMG_Init makes one).
//
// ROM: 0x28E50-0x29360 (Rev 1); yaml name "widget/ScrollMenuGray"
// Data: WidgetScrollMenuGray's vtable (0x800CE9D0).
// BUILD: widget/ScrollMenuGray 28e50
// All 9 functions match.
// =============================================================================

#include "globals.h"
#include "engine/crash.h"
#include "ui/widgets/WidgetScrollMenu.h"

// An entry marked like this is grayed out
#define GRAYED 1

// Make an empty menu with room for `length` entries; `gray` colours the grayed-out ones.
WidgetScrollMenuGray::WidgetScrollMenuGray(u16 length, Color32* gray) : WidgetScrollMenu(length) {
    grayColor = *gray;
    UpButtonFunc = WSMG_ScrollUp;
    DownButtonFunc = WSMG_ScrollDown;
}

// Update the menu each frame, and paint the grayed-out entries gray.
u8 WidgetScrollMenuGray::Tick() {
    width = boundX1 - boundX0;
    height = boundY1 - boundY0;
    u8 ret = WidgetScrollMenu::Tick();
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->items == NULL) return ret;
    for (u16 i = 0; i < sub->numChoices; i++) {
        BaseWidget* entry = sub->items[i];
        if (entry && entry->varU8 == GRAYED)
            entry->SetColor(grayColor.R, grayColor.G, grayColor.B, grayColor.A);
    }
    return ret;
}

// Add an entry; `mark` says whether it is grayed out.
u8 WidgetScrollMenuGray::Append(BaseWidget* entry, u8 mark) {
    if (!WidgetScrollMenu::Append(entry)) return false;
    entry->varU8 = mark;
    return true;
}

// Highlight the first entry that isn't grayed out.
void WidgetScrollMenuGray::SetHighlight() {
    WSMSub* sub = (WSMSub*)substruct;
    for (u16 i = 0; i < sub->numChoices; i++) {
        if (sub->items[i]->varU8 != GRAYED) {
            sub->highlight = i;
            return;
        }
    }
    sub->highlight = 0;
}

// Move the highlight `step` entries (wrapping around), skipping grayed-out ones.
void WidgetScrollMenuGray::SetChoice(s16 step) {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->numChoices == 0) return;
    if (sub->items[sub->highlight] == NULL) return;
    // the old entry goes back to the menu's normal colour
    s16 i = sub->highlight;
    s16 start = i;
    sub->items[i]->SetColor(col.R, col.G, col.B, col.A);
    BaseWidget* entry;
    while (true) {
        i += step;
        if (i < 0) i = sub->numChoices - 1;
        if (i >= sub->numChoices) i = 0;
        if (sub->items[i] == NULL) CRASH("NULL choice found in widgetscrollmenugray", "./menus/widgetscrollmenugray.cpp");
        entry = sub->items[i];
        if (entry->varU8 != GRAYED) break;
        if (i == start) return;
    }
    sub->highlight = i;
    entry->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
}

// Up button: highlight the entry above.
BaseWidget* WSMG_ScrollUp(BaseWidget* handler, BaseWidget* menu) {
    ((WidgetScrollMenuGray*)menu)->SetChoice(-1);
    return NULL;
}

// Down button: highlight the entry below.
BaseWidget* WSMG_ScrollDown(BaseWidget* handler, BaseWidget* menu) {
    ((WidgetScrollMenuGray*)menu)->SetChoice(1);
    return NULL;
}

// Make a gray scroll menu at (x, y) with a clip box and colour, and add it to `parent`.
// With `setColors` the highlight pulses stay in that one colour.
WidgetScrollMenuGray* WSMG_Init(BaseWidget* parent, u16 length, u16 x, u16 y, u16 x0, u16 y0, u16 x1, u16 y1,
                                u8 r, u8 g, u8 b, u8 a, u32 setColors, Color32* gray) {
    WidgetScrollMenuGray* menu = new WidgetScrollMenuGray(length, gray);
    menu->SetCoords(x, y);
    menu->boundX0 = x0;
    menu->boundX1 = x1;
    menu->boundY0 = y0;
    menu->boundY1 = y1;
    menu->SetColor(r, g, b, a);
    if (parent) parent->Link(menu);
    if (!setColors) return menu;
    WSMSub* sub = (WSMSub*)menu->substruct;
    sub->reds[1] = r;
    sub->reds[0] = r;
    sub->greens[1] = g;
    sub->greens[0] = g;
    sub->blues[1] = b;
    sub->blues[0] = b;
    sub->alphas[1] = a;
    sub->alphas[0] = a;
    return menu;
}

// (The destructor, last in this file in the ROM, is the one the compiler makes.)
