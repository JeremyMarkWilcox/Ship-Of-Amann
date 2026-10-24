// =============================================================================
// UI widgets: widget groups
//
// WidgetGroup: a widget that holds a list of other widgets ("items"), each at
// an offset from the group's position. Every frame it moves the items with the
// group, gives them its clip box (and, if asked, its colour), and updates and
// draws them. Its size is the size of the items' bounding box.
//
// Used by: menus that group widgets (e.g. the controller pak and save menus).
//
// ROM: 0x2BC40-0x2C360 (Rev 1)
// Data: "" (heap file name) at 0x800CEDB0, then WidgetGroup's vtable
//   (0x800CEDB8-0x800CEE88). The 8 zero bytes after it are this file's padding
//   (the next file, WidgetMenuChild.cpp, starts its constants at 0x800CEE90).
// =============================================================================
// BUILD: widget/group 2bc40

#include "globals.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "ui/widgets/widgetGroup.h"

#define FILENAME "./menus/widgetgroup.cpp"

#define SLIDE_FRAMES 60

// Make a group with room for `max` items (at least 1).
WidgetGroup::WidgetGroup(u16 max) : BaseWidget() {
    group = NULL;
    groupMax = max;
    groupCount = 0;
    ticked = false;
    if (max == 0) groupMax = 1;
    ALLOCS(group, groupMax * sizeof(WidgetGroupItem), 46);
    N64memset(group, 0, groupMax * sizeof(WidgetGroupItem));
}

// Delete the items (their pictures go to the free queue) and the item list.
WidgetGroup::~WidgetGroup() {
    for (u16 i = 0; i < groupCount; i++) {
        BaseWidget* w = group[i].w;
        if (w && w->borg8) {
            FREEQB8(w->borg8);
            w->borg8 = NULL;
        }
        delete group[i].w;
    }
    HFREE(group, 78);
}

// Widget type number.
u32 WidgetGroup::GetNumber() {
    return WidgetN_Other;
}

// Move the items with the group, give them its clip box (and colour, if
// they asked for it), and update them and the children.
u8 WidgetGroup::Tick() {
    ticked = true;
    for (u16 i = 0; i < groupCount; i++) {
        WidgetGroupItem* item = &group[i];
        BaseWidget* w = item->w;
        w->SetBounds(boundY0, boundX0, boundX1, boundY1);
        w->SetCoords(posX + item->x, posY + item->y);
        if (item->tint) w->SetColor(col.R, col.G, col.B, col.A);
        w->Tick();
    }
    return TickChildren();
}

// Draw the items, then the children (updating first if Tick hasn't run).
Gfx* WidgetGroup::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (!ticked) Tick();
    ticked = false;
    for (u16 i = 0; i < groupCount; i++) g = group[i].w->Render(g, x0, y0, x1, y1);
    return RenderChildren(g, x0, y0, x1, y1);
}

// Width: where the rightmost item ends.
u16 WidgetGroup::GetWidth() {
    width = 0;
    for (u16 i = 0; i < groupCount; i++) {
        u16 right = group[i].x + group[i].w->GetWidth();
        if (width < right) width = right;
    }
    return width;
}

// Height: where the lowest item ends.
u16 WidgetGroup::GetHeight() {
    height = 0;
    for (u16 i = 0; i < groupCount; i++) {
        u16 bottom = group[i].y + group[i].w->GetHeight();
        if (height < bottom) height = bottom;
    }
    return height;
}

// Get item number `index` (NULL if there is none).
BaseWidget* WidgetGroup::GetEntry(u16 index) {
    if (index >= groupCount) return NULL;
    return group[index].w;
}

// Add an item at offset (x, y); `tint`: it takes the group's colour.
void WidgetGroup::AddToGroup(BaseWidget* w, u16 x, u16 y, u32 tint) {
    if (groupCount < groupMax) {
        WidgetGroupItem* item = &group[groupCount++];
        item->w = w;
        item->x = x;
        item->y = y;
        item->tint = tint;
    }
}

// Delete the item `w` and close the gap in the list.
void WidgetGroup::Remove(BaseWidget* w) {
    if (w == NULL) return;
    u16 i;
    for (i = 0; i < groupCount; i++) {
        if (group[i].w == w) break;
    }
    if (i == groupCount) return;
    delete group[i].w;
    groupCount--;
    for (; i < groupCount; i++) {
        WidgetGroupItem* item = &group[i];
        memcpy(item, item + 1, sizeof(WidgetGroupItem));
    }
    N64memset(&group[groupCount], 0, sizeof(WidgetGroupItem));
}

// Move item number `index` by (dx, dy).
void WidgetGroup::Move(u16 index, s16 dx, s16 dy) {
    WidgetGroupItem* item = &group[index];
    // written this way to match the original: x and y read as signed values (found by research)
    s16 x = item->x;
    s16 y = item->y;
    item->x = x + dx;
    item->y = y + dy;
}
