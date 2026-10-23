// =============================================================================
// UI widgets: WidgetScrollList, a vertical list that scrolls smoothly
//
// Keeps a list of entry widgets one below the other (vSpace apart) inside the
// clip box. Up and down move the highlight (itemHighlight) to the next entry
// that is (partly) outside the box and set a new scroll target (yTarget); Tick
// moves the list (yCurr) towards the target by scrollSpeed each frame. A
// returns the list itself.
//
// Used by: the journal and the options menu.
//
// ROM: 0xB1A40-0xB2230 (Rev 1); yaml name "widget/ScrollList"
// =============================================================================
// BUILD: widget/ScrollList b1a40

#include "globals.h"
#include "engine/heapN64.h"
#include "ui/widgets/WidgetScrollList.h"
#include "ui/widgets/Utilities.h"

#define FILENAME "./src/widgetscrolllist.cpp"

// Down: scroll so the next entry that sticks out below the box fits in it
// (only when the list isn't moving).
BaseWidget* WSL_DownFunc(BaseWidget* caller, BaseWidget* list) {
    WSLSub* sub = (WSLSub*)list->substruct;
    if (sub->yCurr != sub->yTarget) return NULL;
    if (sub->itemHighlight < sub->itemCount - 1) {
        do {
            sub->itemHighlight++;
            s16 bottom = sub->items[sub->itemHighlight]->posY + sub->items[sub->itemHighlight]->GetHeight();
            if (list->boundY1 < bottom) {
                sub->yTarget -= bottom - list->boundY1;
                s16 lowest = (list->boundY1 - list->boundY0) - list->GetHeight();   // don't scroll past the end
                if (sub->yTarget < lowest) sub->yTarget = lowest;
                return NULL;
            }
        } while (sub->itemHighlight < sub->itemCount - 1);
    }
    return NULL;
}

// Up: scroll so the previous entry that sticks out above the box fits in it
// (only when the list isn't moving).
BaseWidget* WSL_UpFunc(BaseWidget* caller, BaseWidget* list) {
    WSLSub* sub = (WSLSub*)list->substruct;
    if (sub->yCurr != sub->yTarget) return NULL;
    if (sub->itemHighlight != 0) {
        do {
            sub->itemHighlight--;
            BaseWidget* entry = sub->items[sub->itemHighlight];
            if (entry->posY < list->boundY0) {
                sub->yTarget += list->boundY0 - entry->posY;
                if (sub->yTarget > 0) sub->yTarget = 0;   // don't scroll past the top
                break;
            }
        } while (sub->itemHighlight != 0);
    }
    return NULL;
}

// Left: nothing.
BaseWidget* WSL_LeftFunc(BaseWidget* caller, BaseWidget* list) {
    return NULL;
}

// Right: nothing.
BaseWidget* WSL_RightFunc(BaseWidget* caller, BaseWidget* list) {
    return NULL;
}

// A: the list itself.
BaseWidget* WSL_AFunc(BaseWidget* caller, BaseWidget* list) {
    return list;
}

// Make an empty list with room for `length` entries.
WidgetScrollList::WidgetScrollList(u8 length) : BaseWidget() {
    WSLSub* sub = new WSLSub;
    posX = 0;
    posY = 0;
    width = 0;
    height = 0;
    sub->scrollSpeed = 5;
    sub->unused1 = 32;
    sub->yCurr = 0;
    sub->yTarget = 0;
    UpButtonFunc = WSL_UpFunc;
    DownButtonFunc = WSL_DownFunc;
    AButtonFunc = WSL_AFunc;
    LeftButtonFunc = WSL_LeftFunc;
    RightButtonFunc = WSL_RightFunc;
    fadeIn = NULL;
    fadeOut = NULL;
    sub->itemHighlight = 0;
    sub->itemMax = length;
    sub->itemCount = 0;
    sub->vSpace = 0;
    if (length) {
        sub->items = (BaseWidget**)HALLOC(length * sizeof(BaseWidget*), 134);
        for (int i = 0; i < length; i++) sub->items[i] = NULL;
    }
    else sub->items = NULL;
    substruct = sub;
    SetState(WidgetS_Init);
}

// Delete the entries and the list.
WidgetScrollList::~WidgetScrollList() {
    WSLSub* sub = (WSLSub*)substruct;
    if (sub) {
        for (int i = 0; i < sub->itemCount; i++) {
            if (sub->items[i]) {
                delete sub->items[i];
                sub->items[i] = NULL;
            }
        }
        FREEPTR(sub->items, 169);
        delete sub;
        substruct = NULL;
    }
}

// Draw the entries, then the children.
Gfx* WidgetScrollList::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WSLSub* sub = (WSLSub*)substruct;
    for (int i = 0; i < sub->itemCount; i++) {
        if (sub->items[i]) g = sub->items[i]->Render(g, x0, y0, x1, y1);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Place the entries one below the other (moved by the scroll position), give
// them the list's alpha, then scroll a step towards the target.
u8 WidgetScrollList::Tick() {
    WSLSub* sub = (WSLSub*)substruct;
    int y = 0;
    if (sub->items) {
        for (int i = 0; i < sub->itemCount; i++) {
            BaseWidget* entry = sub->items[i];
            entry->boundX0 = boundX0;
            entry->boundX1 = boundX1;
            entry->boundY0 = boundY0;
            entry->boundY1 = boundY1;
            if (entry->GetNumber() == WidgetN_ClipText || entry->GetNumber() == WidgetN_ShadText)
                Utilities::SetTextWidgetBoundsX(entry, boundX0, boundX1);
            entry->SetCoords(posX, posY + y + sub->yCurr);
            entry->col.A = col.A;
            y += entry->GetHeight() + sub->vSpace;
        }
    }
    SetHeight(y - sub->vSpace);
    if (sub->XCurr > sub->XTarget) {
        sub->XCurr -= sub->scrollSpeed;
        if (sub->XCurr < sub->XTarget) sub->XCurr = sub->XTarget;
    }
    else if (sub->XCurr < sub->XTarget) {
        sub->XCurr += sub->scrollSpeed;
        if (sub->XTarget < sub->XCurr) sub->XCurr = sub->XTarget;
    }
    if (sub->yCurr > sub->yTarget) {
        sub->yCurr -= sub->scrollSpeed;
        if (sub->yCurr < sub->yTarget) sub->yCurr = sub->yTarget;
    }
    else if (sub->yCurr < sub->yTarget) {
        sub->yCurr += sub->scrollSpeed;
        if (sub->yTarget < sub->yCurr) sub->yCurr = sub->yTarget;
    }
    return TickChildren();
}

// Add an entry at the end (hidden at first: alpha 0). Returns false if the list is full.
u8 WidgetScrollList::AddEntry(BaseWidget* entry) {
    WSLSub* sub = (WSLSub*)substruct;
    if (sub->itemCount >= sub->itemMax) return false;
    entry->boundX0 = boundX0;
    entry->boundX1 = boundX1;
    entry->boundY0 = boundY0;
    entry->boundY1 = boundY1;
    entry->col.A = 0;
    sub->items[sub->itemCount] = entry;
    sub->itemCount++;
    return true;
}

// Take `entry` out of the list (it isn't deleted). Returns false if it isn't there.
u8 WidgetScrollList::RemoveEntry(BaseWidget* entry) {
    WSLSub* sub = (WSLSub*)substruct;
    int i;
    for (i = 0; i < sub->itemCount; i++) {
        if (sub->items[i] == entry) break;
    }
    if (i >= sub->itemCount) return false;
    for (; i < sub->itemCount - 1; i++) sub->items[i] = sub->items[i + 1];   // move the later entries up
    sub->items[i] = NULL;
    sub->itemCount--;
    return true;
}

// Widget type number.
u32 WidgetScrollList::GetNumber() {
    return WidgetN_ScrollList;
}
