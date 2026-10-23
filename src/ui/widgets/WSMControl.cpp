// =============================================================================
// UI widgets: the scroll menu's default button functions
//
// WidgetScrollMenu sets these as its button functions: up and down move the
// highlight (wrapping around at both ends) and recolour the old and new
// entries, A returns the highlighted entry, left and right do nothing.
//
// Used by: WidgetScrollMenu (WidgetScrollMenu.cpp).
//
// ROM: 0xB1070-0xB1250 (Rev 1); yaml name "widget/WSM"
// =============================================================================
// BUILD: widget/WSM b1070   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetScrollMenu.h"

// Up: highlight the entry above (from the first, the last).
BaseWidget* WSM_UpFunc(BaseWidget* caller, BaseWidget* menu) {
    WSMSub* sub = (WSMSub*)menu->substruct;
    if (sub->numChoices == 0) return NULL;
    BaseWidget* entry = sub->items[sub->highlight];
    if (entry == NULL) return NULL;
    entry->SetColor(menu->col.R, menu->col.G, menu->col.B, menu->col.A);
    if (sub->highlight == 0) sub->highlight = sub->numChoices - 1;   // wrap to the last
    else sub->highlight--;
    sub->items[sub->highlight]->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
    return NULL;
}

// Down: highlight the entry below (after the last, the first).
BaseWidget* WSM_DownFunc(BaseWidget* caller, BaseWidget* menu) {
    WSMSub* sub = (WSMSub*)menu->substruct;
    if (sub->numChoices == 0) return NULL;
    BaseWidget* entry = sub->items[sub->highlight];
    if (entry == NULL) return NULL;
    entry->SetColor(menu->col.R, menu->col.G, menu->col.B, menu->col.A);
    sub->highlight++;
    if (sub->highlight >= sub->numChoices) sub->highlight = 0;
    sub->items[sub->highlight]->SetColor(sub->col.R, sub->col.G, sub->col.B, sub->col.A);
    return NULL;
}

// Left: nothing.
BaseWidget* WSM_LeftFunc(BaseWidget* caller, BaseWidget* menu) {
    return NULL;
}

// Right: nothing.
BaseWidget* WSM_RightFunc(BaseWidget* caller, BaseWidget* menu) {
    return NULL;
}

// A: the highlighted entry (NULL for an empty menu).
BaseWidget* WSM_AFunc(BaseWidget* caller, BaseWidget* menu) {
    WSMSub* sub = (WSMSub*)menu->substruct;
    if (sub->numChoices) return sub->items[sub->highlight];
    return NULL;
}
