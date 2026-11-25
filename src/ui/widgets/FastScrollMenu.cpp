// =============================================================================
// UI widgets: WidgetFastScrollMenu, a quicker scroll menu for long lists
//
// Like WidgetScrollMenu it shows a list of entries one below the other with a
// pulsing highlight, but it assumes all entries have the same height (the
// first one's). It only moves the entries when the highlight changes (Update)
// or leaves the clip box, and each frame it only updates the highlighted one.
//
// Used by: list menus with many entries.
//
// ROM: 0x29360-0x29E20 (Rev 1); yaml name "widget/FastScrollMenu"
// Data: "", 255.0 and a float conversion constant (0x800CEAA0-0x800CEAAC),
//   then WidgetFastScrollMenu's vtable (0x800CEAB0).
// BUILD: widget/FastScrollMenu 29360
// All 13 functions match.
// =============================================================================

#include "include_rom.h"
#include "globals.h"
#include "engine/heapN64.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "port/mouse_menu.h"   // PORT (U46b)

#define FILENAME "./menus/widgetfastscrollmenu.cpp"

// Make an empty list with room for `length` entries.
WidgetFastScrollMenu::WidgetFastScrollMenu(u16 length) : BaseWidget() {
    WSMSub* sub = new WSMSub;
    sub->yOff = 0;
    sub->blendSign = 1;
    sub->highlight = 0;
    sub->maxCount = length;
    sub->numChoices = 0;
    sub->vSpace = 0;
    if (length) {
        sub->items = (BaseWidget**)HALLOC(length * sizeof(BaseWidget*), 42);
        for (int i = 0; i < length; i++) sub->items[i] = NULL;
    }
    else sub->items = NULL;
    substruct = sub;
}

// Delete the entries and the list.
WidgetFastScrollMenu::~WidgetFastScrollMenu() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub) {
        for (int i = 0; i < sub->numChoices; i++) {
            if (sub->items[i]) {
                delete sub->items[i];
                sub->items[i] = NULL;
            }
        }
        FREEPTR(sub->items, 72);
        delete sub;
        substruct = NULL;
    }
}

// Draw the entries (fading them with the menu), then the children.
Gfx* WidgetFastScrollMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WSMSub* sub = (WSMSub*)substruct;
    Port_MouseTargetFastList(this);   // PORT (U46b): the party pages', shops' and trainers' lists for the mouse
    for (int i = 0; i < sub->numChoices; i++) {
        if (col.A != 0xFF) {
            sub->items[i]->col.A = col.A;
            sub->items[i]->Tick();
        }
        g = sub->items[i]->Render(g, x0, y0, x1, y1);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Keep the highlight in the list and in view, pulse its colour and update it.
u8 WidgetFastScrollMenu::Tick() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->items && sub->numChoices) {
        if (sub->highlight >= sub->numChoices) sub->highlight = sub->numChoices - 1;
        BaseWidget* entry = sub->items[sub->highlight];
        if (entry->posX != posX) AdjustItemsX();
        if (entry->posY < boundY0 || boundY1 <= entry->posY) Update();
        // the highlight colour goes back and forth between the two colours
        sub->blendB += sub->blendSign;
        if (sub->blendB == 0 || sub->blendA - 1 <= sub->blendB) sub->blendSign = -sub->blendSign;
        // each channel: start + (end - start) / steps * step
        // (written this way to match the original: the start colour read first and as
        // volatile, because the ROM reads it again for the sum after the subtraction's read)
        s32 r = *(volatile u8*)&sub->reds[0] + ((sub->reds[1] - sub->reds[0]) / sub->blendA) * sub->blendB;
        s32 g = *(volatile u8*)&sub->greens[0] + ((sub->greens[1] - sub->greens[0]) / sub->blendA) * sub->blendB;
        s32 b = *(volatile u8*)&sub->blues[0] + ((sub->blues[1] - sub->blues[0]) / sub->blendA) * sub->blendB;
        s16 a = *(volatile u8*)&sub->alphas[0] + ((sub->alphas[1] - sub->alphas[0]) / sub->blendA) * sub->blendB;
        float scale = col.A / 255.0f;
        float alpha = a * scale;
        sub->col.R = r;
        sub->col.G = g;
        sub->col.B = b;
        sub->col.A = alpha;
        entry->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
        entry->Tick();
    }
    return TickChildren();
}

// Move the visible entries to the menu's x (from the highlight up, then down).
void WidgetFastScrollMenu::AdjustItemsX() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->items == NULL || sub->numChoices == 0) return;
    u16 i = sub->highlight;
    u16 h = sub->items[0]->GetHeight();
    // the highlighted entry and the ones above it, while they are in view
    for (; i != 0; i--) {
        if (sub->items[i]->posY + h < boundY0) break;
        BaseWidget* entry = sub->items[i];
        entry->posX = posX;
        entry->boundX0 = boundX0;
        entry->Tick();
    }
    if (i == 0) {
        BaseWidget* first = sub->items[i];
        first->posX = posX;
        first->boundX0 = boundX0;
        first->Tick();
    }
    // the ones below it, while they are in view
    i = sub->highlight + 1;
    if (i < sub->numChoices) {
        while (sub->items[i]->posY <= boundY1) {
        top:
            BaseWidget* entry = sub->items[i];
            entry->posX = posX;
            entry->boundX0 = boundX0;
            entry->Tick();
            // written this way to match the original: a never-taken jump (k == i) that cse removes again. It gives
            // the loop-top label a second use, which stops cse from sharing the exit test's `i << 2` with the body.
            { u16 k = i; if (k != i) goto top; }
            i++;
            if (i >= sub->numChoices) return;
        }
    }
}

// Scroll so the highlight is in view, then place, colour and update every entry.
void WidgetFastScrollMenu::Update() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->items == NULL || sub->numChoices == 0) return;
    BaseWidget* entry = sub->items[sub->highlight];
    u16 h = entry->GetHeight();
    int y = posY + sub->yOff + h * sub->highlight;
    if (boundY1 < y + h) sub->yOff -= (y + h) - boundY1;
    if (y < boundY0) sub->yOff += boundY0 - y;
    for (int i = 0; i < sub->numChoices; i++) {
        entry = sub->items[i];
        entry->boundX0 = boundX0;
        entry->boundX1 = boundX1;
        entry->boundY0 = boundY0;
        entry->boundY1 = boundY1;
        entry->SetCoords(posX, posY + sub->yOff + h * i);   // (h * i, not a running sum: as in the ROM)
        if (i == sub->highlight) entry->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
        else entry->SetColor(col.R, col.G, col.B, col.A);
        entry->Tick();
    }
}

// Add an entry at the end of the list. (The list must have room.)
u8 WidgetFastScrollMenu::Append(BaseWidget* entry) {
    WSMSub* sub = (WSMSub*)substruct;
    sub->items[sub->numChoices] = entry;
    sub->numChoices++;
    return true;
}

// Up button: highlight the entry above (wrapping around).
BaseWidget* WidgetFastScrollMenu::UpFunc() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->numChoices == 0) return NULL;
    u16 i = sub->highlight;
    if (sub->items[i]) sub->highlight = (i ? i : sub->numChoices) - 1;
    Update();
    return NULL;
}

// Down button: highlight the entry below (wrapping around).
BaseWidget* WidgetFastScrollMenu::DownFunc() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->numChoices == 0) return NULL;
    u16 i = sub->highlight;
    if (sub->items[i]) {
        sub->highlight = i + 1;
        if (sub->highlight >= sub->numChoices) sub->highlight = 0;
    }
    Update();
    return NULL;
}

// A button: the highlighted entry.
BaseWidget* WidgetFastScrollMenu::AFunc() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->numChoices) return sub->items[sub->highlight];
    return NULL;
}

// The list's height: all entries are as tall as the first one.
u16 WidgetFastScrollMenu::GetHeight() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub->items == NULL) return 0;
    if (sub->numChoices) return sub->numChoices * sub->items[0]->GetHeight();
    return 0;
}

// Set the entries' colour (r, g, b, a), the highlight's second colour (r1 ... a1)
// and how many steps the highlight takes between them (blend).
void WidgetFastScrollMenu::SetColors(u8 r, u8 g, u8 b, u8 a, u8 r1, u8 g1, u8 b1, u8 a1, u16 blend) {
    WSMSub* sub = (WSMSub*)substruct;
    sub->blendSign = 1;
    sub->col.R = r;
    sub->reds[0] = r;
    sub->col.G = g;
    sub->greens[0] = g;
    sub->col.B = b;
    sub->blues[0] = b;
    sub->col.A = a;
    sub->alphas[0] = a;
    sub->reds[1] = r1;
    sub->greens[1] = g1;
    sub->blues[1] = b1;
    sub->alphas[1] = a1;
    sub->blendA = blend;
    sub->blendB = 0;
}

// Widget type number.
u32 WidgetFastScrollMenu::GetNumber() {
    return WidgetN_ScrollMenu;
}
