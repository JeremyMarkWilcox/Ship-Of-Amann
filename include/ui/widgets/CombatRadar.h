// The combat radar widget.
// Code: src/combat/ui/CombatRadar.cpp

#pragma once

#include "ui/widgets/WidgetBorg8.h"

//radar show friends/foes on battlefield.
class WidgetCombatRadar: public BaseWidget{
    public:
    WidgetBorg8* compass;
    s16 glow;
    s8 glowDelta;
    WidgetCombatRadar();
    ~WidgetCombatRadar();
    u8 Tick();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u32 GetNumber();
};

