// =============================================================================
// UI widgets: WidgetMenu, an empty widget that holds other widgets
//
// The base class of the game's menus: a widget at (0, 0) with no size or
// picture of its own, that just draws and updates its children.
//
// Used by: every menu class (InputMenu, PauseWidget, WidgetCredits, ...).
//
// ROM: 0xB0660-0xB0730 (Rev 1)
// Data: WidgetMenu's vtable (0x800D60B0).
// =============================================================================
// BUILD: widget/WidgetMenu b0660   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/widgets/WidgetMenu.h"

// Make an empty menu at (0, 0).
WidgetMenu::WidgetMenu() : BaseWidget() {
    posX = 0;
    posY = 0;
    width = 0;
    height = 0;
    substruct = NULL;
    state = WidgetS_Init;
}

// (Nothing of its own to free.)
WidgetMenu::~WidgetMenu() {}

// Draw the children.
Gfx* WidgetMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    return RenderChildren(g, x0, y0, x1, y1);
}

// Update the children.
u8 WidgetMenu::Tick() {
    return TickChildren();
}

// Widget type number.
u32 WidgetMenu::GetNumber() {
    return WidgetN_Menu;
}
