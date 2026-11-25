// =============================================================================
// UI widgets: WidgetScrollMenu, a vertical list of entries with a highlight
//
// Keeps a list of entry widgets (usually texts) one below the other, inside
// the clip box. The highlighted entry pulses between two colours; the list
// scrolls (yOff) so the highlighted entry stays visible, or stays centered on
// the menu's y with flag 8. Flag 1 lines the entries up on the left at the
// menu's x, flag 2 on the right, neither centers them. The button functions
// (WSM_UpFunc ...) are in the widget/WSM file.
//
// Used by: most list menus (options, shops, the trap menu's choices ...).
//
// ROM: 0xB0730-0xB1070 (Rev 1); yaml name "widget/ScrollMenu"
// Data: "", 255.0 and float conversion constants (0x800D6180-0x800D618C),
//   then WidgetScrollMenu's vtable (0x800D6190).
// =============================================================================
// BUILD: widget/ScrollMenu b0730

#include "port/mouse_menu.h"   // PORT (U45)
#include "globals.h"
#include "engine/heapN64.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/ShadowText.h"
#include "ui/widgets/Utilities.h"

#define FILENAME "./src/widgetscrollmenu.cpp"

// Fill in a colour.
static inline void SetColor32(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
}

// Make an empty list with room for `length` entries.
WidgetScrollMenu::WidgetScrollMenu(u16 length) : BaseWidget() {
    WSMSub* sub = new WSMSub;
    posX = 0;
    posY = 0;
    width = 0;
    height = 0;
    // written this way to match the original: the fields filled in this order (colours in
    // field order, then the zeros)
    sub->flag = 1;
    sub->scrollSpeed = 10;
    sub->blendSign = 1;
    sub->reds[0] = 100;
    sub->reds[1] = 255;
    sub->greens[0] = 100;
    sub->greens[1] = 255;
    sub->blues[0] = 100;
    sub->blues[1] = 255;
    sub->alphas[0] = 100;
    sub->alphas[1] = 255;
    sub->blendA = 20;
    sub->yOff = 0;
    sub->yTarget = 0;
    sub->col.R = 225;
    sub->col.G = 225;
    sub->col.B = 225;
    sub->col.A = 225;
    sub->blendB = 0;
    boundY1 = SCREEN_HEIGHT;
    boundX1 = SCREEN_WIDTH;
    boundY0 = 0;
    boundX0 = 0;
    UpButtonFunc = WSM_UpFunc;
    DownButtonFunc = WSM_DownFunc;
    AButtonFunc = WSM_AFunc;
    LeftButtonFunc = WSM_LeftFunc;
    RightButtonFunc = WSM_RightFunc;
    fadeIn = NULL;
    fadeOut = NULL;
    sub->highlight = 0;
    sub->maxCount = length;
    sub->numChoices = 0;
    sub->vSpace = 0;
    if (length) {
        sub->items = (BaseWidget**)HALLOC(length * sizeof(BaseWidget*), 89);
        for (int i = 0; i < length; i++) sub->items[i] = NULL;
    }
    else sub->items = NULL;
    substruct = sub;
    SetState(WidgetS_Init);
}

// Delete the entries and the list.
WidgetScrollMenu::~WidgetScrollMenu() {
    WSMSub* sub = (WSMSub*)substruct;
    if (sub) {
        for (int i = 0; i < sub->numChoices; i++) {
            if (sub->items[i]) {
                delete sub->items[i];
                sub->items[i] = NULL;
            }
        }
        FREEPTR(sub->items, 124);
        delete sub;
        substruct = NULL;
    }
}

// Draw the entries, then the children.
Gfx* WidgetScrollMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WSMSub* sub = (WSMSub*)substruct;
    Port_MouseTargetList(this, false);   // PORT (U45, Q48): the entries the mouse can point at
    for (int i = 0; i < sub->numChoices; i++) {
        if (sub->items[i]) g = sub->items[i]->Render(g, x0, y0, x1, y1);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Pulse the highlight colour, place the entries one below the other (keeping
// the highlighted one in view), colour them and update them.
u8 WidgetScrollMenu::Tick() {
    WSMSub* sub = (WSMSub*)substruct;
    int y = 0;
    if (sub->items) {
        // the highlight colour goes back and forth between the two colours
        sub->blendB += sub->blendSign;
        if (sub->blendB == 0 || sub->blendA - 1 <= sub->blendB) sub->blendSign = -sub->blendSign;
        // each channel: start + (end - start) / steps * step. (The start colour is read
        // first and as volatile, as in the original: the ROM reads it again for the sum,
        // after the subtraction's read, instead of reusing it.)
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
        for (int i = 0; i < sub->numChoices; i++) {
            BaseWidget* entry = sub->items[i];
            entry->boundX0 = boundX0;
            entry->boundX1 = boundX1;
            entry->boundY0 = boundY0;
            entry->boundY1 = boundY1;
            if (sub->flag & 1) entry->SetCoords(posX, posY + y + sub->yOff);   // left
            else if (sub->flag & 2)                                             // right
                entry->SetCoords(posX - entry->GetWidth(), posY + y + sub->yOff);
            else                                                                 // centered
                entry->SetCoords(posX - (u16)(entry->GetWidth() >> 1), posY + y + sub->yOff);
            if (entry->GetNumber() == WidgetN_ClipText || entry->GetNumber() == WidgetN_ShadText)
                Utilities::SetTextWidgetBoundsX(entry, boundX0, boundX1);
            int h = entry->GetHeight();
            y += h + sub->vSpace;
            if (i == sub->highlight) {
                s16 entryY = entry->posY;
                if (sub->flag & 8) sub->yOff += posY - (entryY + h / 2);   // keep it centered
                else {                                                     // keep it in view
                    if (entryY + h > boundY1) sub->yOff -= (entryY + h) - boundY1;
                    if (entryY < boundY0) sub->yOff += boundY0 - entryY;
                }
                entry->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
                if (entry->GetNumber() == WidgetN_ShadText) ((WSTSub*)entry->substruct)->hasShadow = false;
                entry->Tick();
            }
            else {
                entry->SetColor(col.R, col.G, col.B, col.A);
                if (entry->GetNumber() == WidgetN_ShadText) ((WSTSub*)entry->substruct)->hasShadow = true;
                entry->Tick();
            }
        }
    }
    SetHeight(y - sub->vSpace);
    return TickChildren();
}

// Add an entry at the end of the list. (The list must have room.)
u8 WidgetScrollMenu::Append(BaseWidget* entry) {
    WSMSub* sub = (WSMSub*)substruct;
    entry->boundX0 = boundX0;
    entry->boundX1 = boundX1;
    entry->boundY0 = boundY0;
    entry->boundY1 = boundY1;
    entry->Tick();
    sub->items[sub->numChoices] = entry;
    sub->numChoices++;
    return true;
}

// Take `entry` out of the list (it isn't deleted). Returns false if it isn't there.
u8 WidgetScrollMenu::Remove(BaseWidget* entry) {
    WSMSub* sub = (WSMSub*)substruct;
    int i;
    for (i = 0; i < sub->numChoices; i++) {
        if (sub->items[i] == entry) break;
    }
    if (i >= sub->numChoices) return false;
    for (; i < sub->numChoices - 1; i++) sub->items[i] = sub->items[i + 1];   // move the later entries up
    sub->items[i] = NULL;
    sub->numChoices--;
    return true;
}

// Set the layout flags (1 left, 2 right, 8 keep the highlight centered).
void WidgetScrollMenu::SetFlags(u8 flags) {
    ((WSMSub*)substruct)->flag = flags;
}

// Widget type number.
u32 WidgetScrollMenu::GetNumber() {
    return WidgetN_ScrollMenu;
}
