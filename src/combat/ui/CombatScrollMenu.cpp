// =============================================================================
// UI widgets: WidgetCombatScrollMenu, the scroll menu of the battle menus
//
// A WidgetScrollMenu whose entries all start at the menu's x, one below the
// other. The list slides smoothly (scrollSpeed pixels per frame) towards the
// scroll position that keeps the highlighted entry in view, and the
// highlighted entry is drawn in a colour that pulses between the menu's
// highlight colour and the entry's own colour. Up and down wrap around.
//
// Used by: WidgetChoiceDia (the battle menus: spells, items, skills).
//
// ROM: 0x28710-0x28E50 (Rev 1); yaml name "widget/CombatScrollMenu"
// Data: four float conversion constants (0x800CE8F0-0x800CE8FC), then
//   WidgetCombatScrollMenu's vtable (0x800CE900).
// BUILD: widget/CombatScrollMenu 28710
// All 7 functions match.
// =============================================================================

#include "port/mouse_menu.h"   // PORT (U45)
#include "globals.h"
#include "lib/stringN64.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/CombatScrollMenu.h"

// Up button: highlight the entry above (the last one after the first).
BaseWidget* WCSM_UpFunc(BaseWidget* w0, BaseWidget* w1) {
    WSMSub* sub = (WSMSub*)w1->substruct;
    u16 count = sub->numChoices;
    if (count == 0) return NULL;
    if (sub->highlight == 0) sub->highlight = count - 1;
    else sub->highlight--;
    return NULL;
}

// Down button: highlight the entry below (the first one after the last).
BaseWidget* WCSM_DownFunc(BaseWidget* w0, BaseWidget* w1) {
    WSMSub* sub = (WSMSub*)w1->substruct;
    if (sub->numChoices == 0) return NULL;
    if (sub->highlight == sub->numChoices - 1) sub->highlight = 0;
    else sub->highlight++;
    return NULL;
}

// Make an empty menu with room for `choices` entries.
WidgetCombatScrollMenu::WidgetCombatScrollMenu(u8 choices) : WidgetScrollMenu(choices) {
    UpButtonFunc = WCSM_UpFunc;
    DownButtonFunc = WCSM_DownFunc;
}

// Place the entries, keep the highlighted one in view and slide the list.
u8 WidgetCombatScrollMenu::Tick() {
    WSMSub* sub = (WSMSub*)substruct;
    int y = 0;
    if (sub->items) {
        // the highlight colour goes back and forth (see Render)
        sub->blendB += sub->blendSign;
        if (sub->blendB == 0 || sub->blendA - 1 <= sub->blendB) sub->blendSign = -sub->blendSign;
        for (int i = 0; i < sub->numChoices; i++) {
            BaseWidget* entry = sub->items[i];
            entry->boundX0 = boundX0;
            entry->boundX1 = boundX1;
            entry->boundY0 = boundY0;
            entry->boundY1 = boundY1;
            entry->SetCoords(posX, posY + y + sub->yOff);
            u16 h = entry->GetHeight();
            y += entry->GetHeight() + sub->vSpace;
            if (i == sub->highlight) {
                // aim the scroll so the entry is inside the clip box (once the last aim is reached)
                s16 entryY = entry->posY;
                int bottom = entryY + h;
                if (boundY1 < bottom && sub->yOff == (s16)sub->yTarget) {
                    s16 below = bottom - boundY1;
                    sub->yTarget -= below;
                }
                if (entryY < boundY0 && sub->yOff == (s16)sub->yTarget) {
                    // (written this way to match the original: the aim read as signed,
                    // which decides the registers of the whole block)
                    s16 above = boundY0 - entryY;
                    sub->yTarget = (s16)sub->yTarget + above;
                }
            }
        }
    }
    SetHeight(y);
    // slide towards the aim, scrollSpeed pixels per frame
    if ((s16)sub->XOff > (s16)sub->xTarget) {
        sub->XOff -= sub->scrollSpeed;
        if ((s16)sub->XOff < (s16)sub->xTarget) sub->XOff = sub->xTarget;
    }
    else if ((s16)sub->XOff < (s16)sub->xTarget) {
        sub->XOff += sub->scrollSpeed;
        if ((s16)sub->xTarget < (s16)sub->XOff) sub->XOff = sub->xTarget;
    }
    if (sub->yOff > (s16)sub->yTarget) {
        sub->yOff -= sub->scrollSpeed;
        if (sub->yOff < (s16)sub->yTarget) sub->yOff = sub->yTarget;
    }
    else if (sub->yOff < (s16)sub->yTarget) {
        sub->yOff += sub->scrollSpeed;
        if ((s16)sub->yTarget < sub->yOff) sub->yOff = sub->yTarget;
    }
    return TickChildren();
}

// Mix two colours: t = 0 gives `from`, t = 1 gives `to`.
void BlendColors(Color32 from, Color32 to, Color32* out, float t) {
    out->R = from.R + (u32)((to.R - from.R) * t);
    out->G = from.G + (u32)((to.G - from.G) * t);
    out->B = from.B + (u32)((to.B - from.B) * t);
    out->A = from.A + (u32)((to.A - from.A) * t);
}

// A colour made from its four parts.
static inline Color32 MakeColor(const u8& r, const u8& g, const u8& b, const u8& a) {
    // (the 64-byte stack slot of the caller's colour, which the game's compiler puts
    // between it and c; see STACK_PAD)
    u8 callerPad[56];
    Color32 c;
    CLEAR(&c);
    c.R = r;
    c.G = g;
    c.B = b;
    c.A = a;
    return c;
}

// BlendColors takes each colour as one word in a register. Seen that way, the two copies
// made to pass the colours can be written out (written this way to match the original:
// the game's compiler gave each such copy its own 64-byte stack slot, GCC 2.95 does not).
// PORT: a wrapper (was an asm label calling BlendColors with each colour passed as its word): the
// words go back into Color32s byte for byte.
static void BlendColorsW(u32 from, u32 to, Color32* out, float t) {
    Color32 a, b;
    memcpy(&a, &from, sizeof(a));
    memcpy(&b, &to, sizeof(b));
    BlendColors(a, b, out, t);
}
union ColorArg { Color32 c; u32 word; u8 slot[64]; };

// Draw the entries; the highlighted one in its pulsing colour.
Gfx* WidgetCombatScrollMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WSMSub* sub = (WSMSub*)substruct;
    Port_MouseTargetList(this, true);   // PORT (U45, Q48): the entries the mouse can point at
    for (int i = 0; i < sub->numChoices; i++) {
        BaseWidget* entry = sub->items[i];
        if (entry == NULL) continue;
        if (i != sub->highlight) {
            g = entry->Render(g, x0, y0, x1, y1);
            continue;
        }
        Color32 own = MakeColor(entry->col.R, entry->col.G, entry->col.B, entry->col.A);
        STACK_PAD(own);
        Color32 start = MakeColor(sub->reds[0], sub->greens[0], sub->blues[0], sub->alphas[0]);
        STACK_PAD(start);
        Color32 blend;
        STACK_PAD(blend);
        float step = (float)sub->blendB / (float)sub->blendA;   // (written this way to match the original: the blend step computed first)
        ColorArg from, to;   // the copies passed to BlendColors (see ColorArg)
        from.c = start;
        to.c = own;
        BlendColorsW(from.word, to.word, &blend, step);
        entry->SetColor(blend.R, blend.G, blend.B, blend.A);
        g = entry->Render(g, x0, y0, x1, y1);
        entry->SetColor(own.R, own.G, own.B, own.A);
    }
    return RenderChildren(g, x0, y0, x1, y1);
}

// Nothing of its own to free.
WidgetCombatScrollMenu::~WidgetCombatScrollMenu() {}
