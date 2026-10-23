// Scroll arrows for lists.
// Code: src/ui/widgets/WidgetScrollArrows.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"

//Arrows on the side of lists (inventory, journal, etc.)
class WidgetScrollArrows : public BaseWidget{
    public:
    BaseWidget* scrollMenu;
    WidgetScrollArrows(BaseWidget *scroll,BaseWidget *arrowA,BaseWidget *arrowB,u16 h);
    ~WidgetScrollArrows();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u32 GetNumber();
};

struct WSA_Sub{
    BaseWidget* arrowA;
    BaseWidget* arrowB;
    u8 bottom;
};