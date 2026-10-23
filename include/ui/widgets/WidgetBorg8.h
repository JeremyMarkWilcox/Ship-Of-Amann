// A widget that shows a Borg 8 picture.
// Code: src/ui/widgets/WidgetBorg8.cpp

#pragma once

#include "ui/widgets/BaseWidget.h"

// widget type used for displaying icons and images.
class WidgetBorg8 : public BaseWidget {
public:
WidgetBorg8(Borg8Header* b8);
~WidgetBorg8();
Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
u8 Tick();
u32 GetNumber();
};

//macro to make blank widget
#define WigetB8Blank new WidgetBorg8(NULL)
//macro to make widget from Borg8 Index
#define WidgetB8(index) new WidgetBorg8(loadBorg8(index))
//macro to make portrait widget from entityID
#define WidgetB8Port(id) WidgetB8(gEntityDB->GetPortrait(id))
//macro to make party portrait widget from index
#define WidgetB8PartyPort(index) WidgetB8Port(PARTY->Members[index]->ID)