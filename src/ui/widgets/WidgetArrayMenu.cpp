// =============================================================================
// UI widgets: WidgetArrayMenu, a grid of entries (rows of `rowSize` columns)
//
// Keeps a list of entry widgets laid out in a grid inside the clip box: each
// row has `rowSize` entries spread evenly across the width, rows are one entry
// height plus `vSpace` apart. The d-pad moves the selection (entryPos) and
// wraps around inside the row or column; A returns the selected entry.
//
// Used by: the name entry screen (the letter grid).
//
// ROM: 0xB1250-0xB1A40 (Rev 1); yaml name "widget/WAM"
// =============================================================================
// BUILD: widget/WAM b1250

#include "globals.h"
#include "engine/heapN64.h"
#include "ui/widgets/WidgetArrayMenu.h"
#include "ui/widgets/Utilities.h"

#define FILENAME "./src/widgetarraymenu.cpp"

// Up: the entry one row above (from the top row, the last row's entry in this column).
BaseWidget* WAM_UpFunc(BaseWidget* caller, BaseWidget* menu) {
    WAMSub* sub = (WAMSub*)menu->substruct;
    if (sub->entryCount == 0) return NULL;
    if (sub->entryPos - sub->rowSize >= 0) sub->entryPos -= sub->rowSize;
    else {   // wrap to the bottom
        while (sub->entryPos + sub->rowSize < sub->entryCount) sub->entryPos += sub->rowSize;
    }
    return sub->entries[sub->entryPos];
}

// Down: the entry one row below (from the bottom row, the top row's entry in this column).
BaseWidget* WAM_DownFunc(BaseWidget* caller, BaseWidget* menu) {
    WAMSub* sub = (WAMSub*)menu->substruct;
    if (sub->entryCount == 0) return NULL;
    if (sub->entryPos + sub->rowSize < sub->entryCount) sub->entryPos += sub->rowSize;
    else {   // wrap to the top
        while (sub->entryPos - sub->rowSize >= 0) sub->entryPos -= sub->rowSize;
    }
    return sub->entries[sub->entryPos];
}

// Left: the entry to the left (from the first column, the row's last entry).
BaseWidget* WAM_LeftFunc(BaseWidget* caller, BaseWidget* menu) {
    WAMSub* sub = (WAMSub*)menu->substruct;
    if (sub->entryCount == 0) return NULL;
    if (sub->entryPos % sub->rowSize == 0) {   // wrap to the row's end
        if (sub->entryPos + sub->rowSize - 1 < sub->entryCount) sub->entryPos += sub->rowSize - 1;
        else sub->entryPos = sub->entryCount - 1;
    }
    else sub->entryPos--;
    return sub->entries[sub->entryPos];
}

// Right: the entry to the right (from the row's last entry, the first column).
BaseWidget* WAM_RightFunc(BaseWidget* caller, BaseWidget* menu) {
    WAMSub* sub = (WAMSub*)menu->substruct;
    if (sub->entryCount == 0) return NULL;
    if (sub->entryPos < sub->entryCount - 1) {
        int right = sub->entryPos + 1;
        if (right % sub->rowSize == 0) sub->entryPos = right - sub->rowSize;   // wrap to the row's start
        else sub->entryPos = right;
    }
    else sub->entryPos -= sub->entryPos % sub->rowSize;   // the last entry: to its row's start
    return sub->entries[sub->entryPos];
}

// A: the selected entry.
BaseWidget* WAM_AFunc(BaseWidget* caller, BaseWidget* menu) {
    WAMSub* sub = (WAMSub*)menu->substruct;
    return sub->entries[sub->entryPos];
}

// Make an empty grid with room for `length` entries, 2 per row.
WidgetArrayMenu::WidgetArrayMenu(u16 length) : BaseWidget() {
    WAMSub* sub = new WAMSub;
    sub->rowSize = 2;
    sub->entryCount = 0;
    sub->vSpace = 5;
    sub->entryCap = length;
    sub->entryPos = 0;
    sub->yOff = 0;
    posX = 0;
    posY = 0;
    width = 0;
    height = 0;
    UpButtonFunc = WAM_UpFunc;
    DownButtonFunc = WAM_DownFunc;
    LeftButtonFunc = WAM_LeftFunc;
    RightButtonFunc = WAM_RightFunc;
    AButtonFunc = WAM_AFunc;
    if (length) {
        sub->entries = (BaseWidget**)HALLOC(length * sizeof(BaseWidget*), 179);
        for (int i = 0; i < length; i++) sub->entries[i] = NULL;
    }
    else sub->entries = NULL;
    substruct = sub;
    state = WidgetS_Init;
}

// Delete the entries and the list.
WidgetArrayMenu::~WidgetArrayMenu() {
    WAMSub* sub = (WAMSub*)substruct;
    if (sub) {
        for (int i = 0; i < sub->entryCap; i++) {
            if (sub->entries[i]) {
                delete sub->entries[i];
                sub->entries[i] = NULL;
            }
        }
        HFREE(sub->entries, 212);
        delete sub;
        substruct = NULL;
    }
}

// Draw the entries, then the children.
Gfx* WidgetArrayMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WAMSub* sub = (WAMSub*)substruct;
    for (int i = 0; i < sub->entryCount; i++) {
        BaseWidget* entry = sub->entries[i];
        if (entry) g = entry->Render(g, x0, y0, x1, y1);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Place the entries in the grid (all are taken to be as tall as the first),
// colour them and fit texts into the clip box.
u8 WidgetArrayMenu::Tick() {
    WAMSub* sub = (WAMSub*)substruct;
    u16 columns = sub->rowSize;
    int columnWidth = (boundX1 - boundX0) / columns;
    if (sub->entries) {
        int rowHeight = sub->vSpace + sub->entries[0]->GetHeight();
        for (int i = 0; i < sub->entryCount; i++) {
            BaseWidget* entry = sub->entries[i];
            entry->boundX0 = boundX0;
            entry->boundX1 = boundX1;
            entry->boundY0 = boundY0;
            entry->boundY1 = boundY1;
            entry->SetColor(col.R, col.G, col.B, col.A);
            if (entry->GetNumber() == WidgetN_ClipText || entry->GetNumber() == WidgetN_ShadText)
                Utilities::SetTextWidgetBoundsX(entry, boundX0, boundX1);
            entry->SetCoords(posX + (i % columns) * columnWidth,
                             posY + sub->yOff + (i / columns) * rowHeight);
        }
    }
    return TickChildren();
}

// Add an entry at the end. Returns false if the grid is full.
u8 WidgetArrayMenu::AddEntry(BaseWidget* entry) {
    WAMSub* sub = (WAMSub*)substruct;
    if (sub->entryCount >= sub->entryCap) return false;
    entry->boundX0 = boundX0;
    entry->boundX1 = boundX1;
    entry->boundY0 = boundY0;
    entry->boundY1 = boundY1;
    entry->Tick();
    sub->entries[sub->entryCount] = entry;
    sub->entryCount++;
    return true;
}

// Take `entry` out of the grid (it isn't deleted). Returns false if it isn't there.
u8 WidgetArrayMenu::RemoveEntry(BaseWidget* entry) {
    WAMSub* sub = (WAMSub*)substruct;
    int i;
    for (i = 0; i < sub->entryCount; i++) {
        if (sub->entries[i] == entry) break;
    }
    if (i >= sub->entryCount) return false;
    for (; i < sub->entryCount - 1; i++) sub->entries[i] = sub->entries[i + 1];   // move the later entries up
    sub->entries[i] = NULL;
    sub->entryCount--;
    return true;
}

// Widget type number.
u32 WidgetArrayMenu::GetNumber() {
    return WidgetN_ArrayMenu;
}
