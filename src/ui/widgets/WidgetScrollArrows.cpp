// =============================================================================
// UI widgets: WidgetScrollArrows, the up/down arrows beside a scrolling list
//
// Sits to the left of a list widget (a scroll menu, array menu or scroll list)
// with one arrow at the top (arrowA) and one at the bottom (arrowB). Each
// frame an arrow fades in while entries are hidden past its end of the list,
// and fades out when there are none.
//
// Used by: the journal, shops, the trainer menu and combat menus.
//
// ROM: 0xB2230-0xB27F0 (Rev 1); yaml name "widget/ScrollArrows"
// =============================================================================
// BUILD: widget/ScrollArrows b2230

#include "globals.h"
#include "ui/widgets/WidgetScrollArrows.h"
#include "ui/widgets/WidgetArrayMenu.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetScrollList.h"

// Make the arrows for `scroll`, as tall as `h` (-1: as tall as its clip box;
// 0: the arrows aren't placed).
WidgetScrollArrows::WidgetScrollArrows(BaseWidget* scroll, BaseWidget* arrowA, BaseWidget* arrowB, u16 h)
    : BaseWidget() {
    WSA_Sub* sub = new WSA_Sub;
    scrollMenu = scroll;
    posX = scrollMenu->posX - arrowA->GetWidth();
    posY = scrollMenu->posY;
    width = arrowA->GetWidth();
    height = h;
    if (h == (u16)-1) height = scrollMenu->boundY1 - scrollMenu->boundY0;
    sub->arrowA = arrowA;
    sub->arrowB = arrowB;
    sub->bottom = 20;
    if (h) {
        sub->arrowA->SetCoords(posX, posY);
        sub->arrowB->SetCoords(posX, posY + height - sub->arrowB->GetHeight());
    }
    sub->arrowA->col.A = 0;
    sub->arrowB->col.A = 0;
    substruct = sub;
    state = WidgetS_Init;
}

// Delete both arrows.
WidgetScrollArrows::~WidgetScrollArrows() {
    WSA_Sub* sub = (WSA_Sub*)substruct;
    if (sub) {
        if (sub->arrowA) {
            delete sub->arrowA;
            sub->arrowA = NULL;
        }
        if (sub->arrowB) {
            delete sub->arrowB;
            sub->arrowB = NULL;
        }
        delete sub;
        substruct = NULL;
    }
}

// Draw both arrows, then the children.
Gfx* WidgetScrollArrows::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WSA_Sub* sub = (WSA_Sub*)substruct;
    g = sub->arrowA->Render(g, x0, y0, x1, y1);
    g = sub->arrowB->Render(g, x0, y0, x1, y1);
    return RenderChildren(g, x0, y0, x1, y1);
}

// Place the arrows, fade each one in or out depending on whether entries are
// hidden past its end of the list, and colour them.
u8 WidgetScrollArrows::Tick() {
    WSA_Sub* sub = (WSA_Sub*)substruct;
    if (height) {
        sub->arrowA->SetCoords(posX, posY);
        sub->arrowB->SetCoords(posX, posY + height - sub->arrowB->GetHeight());
    }
    BaseWidget** items = NULL;
    u32 count = 0;
    switch ((s32)scrollMenu->GetNumber()) {
        case WidgetN_ArrayMenu: {
            WAMSub* list = (WAMSub*)scrollMenu->substruct;
            items = list->entries;
            count = list->entryCount;
            break;
        }
        case WidgetN_ScrollMenu: {
            WSMSub* list = (WSMSub*)scrollMenu->substruct;
            items = list->items;
            count = list->numChoices;
            break;
        }
        case WidgetN_ScrollList: {
            WSLSub* list = (WSLSub*)scrollMenu->substruct;
            items = list->items;
            count = list->itemCount;
            break;
        }
    }
    if (items && count != 0) {
        BaseWidget* last = items[count - 1];
        BaseWidget* arrow;
        // The top arrow: is the first entry (partly) above the box?
        if (items[0]->posY >= scrollMenu->boundY0) {
            arrow = sub->arrowA;
            if (arrow->col.A > sub->bottom) arrow->col.A -= sub->bottom;
            else arrow->col.A = 0;
        }
        else {
            arrow = sub->arrowA;
            if (arrow->col.A < 255 - sub->bottom) arrow->col.A += sub->bottom;
            else arrow->col.A = 255;
        }
        // The bottom arrow: is the last entry (partly) below the box?
        if (last->posY + last->GetHeight() <= scrollMenu->boundY1) {
            arrow = sub->arrowB;
            if (arrow->col.A > sub->bottom) arrow->col.A -= sub->bottom;
            else arrow->col.A = 0;
        }
        else {
            arrow = sub->arrowB;
            if (arrow->col.A < 255 - sub->bottom) arrow->col.A += sub->bottom;
            else arrow->col.A = 255;
        }
    }
    sub->arrowA->SetColor(col.R, col.G, col.B,
                          (sub->arrowA->col.A * (u8)(col.A / 255)) * fadeFloatMirror);
    sub->arrowB->SetColor(col.R, col.G, col.B,
                          (sub->arrowB->col.A * (u8)(col.A / 255)) * fadeFloatMirror);
    return TickChildren();
}

// Widget type number.
u32 WidgetScrollArrows::GetNumber() {
    return WidgetN_ScrollArrows;
}
