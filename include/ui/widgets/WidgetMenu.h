// A plain menu widget.
// Code: src/ui/widgets/WidgetMenu.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"

// Menu Widget base class
class WidgetMenu : public BaseWidget {
    public:
    WidgetMenu();
    ~WidgetMenu();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u32 GetNumber();
};