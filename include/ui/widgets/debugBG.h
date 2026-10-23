// A debug background box widget.
// Code: src/ui/widgets/WidgetDebugBG.cpp

#pragma once

#include "ui/widgets/BaseWidget.h"

class WidgetDebugBG: public BaseWidget{
    public:
    WidgetDebugBG();
    WidgetDebugBG(s32 r, s32 g, s32 b, s32 a);   // (ints, like SetColor: the ROM never masks them)
    ~WidgetDebugBG();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    u32 GetNumber();
};