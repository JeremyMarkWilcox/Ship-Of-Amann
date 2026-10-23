// A menu of widgets in an array.
// Code: src/ui/widgets/WidgetArrayMenu.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"

//WidgetArrayMenu's substruct
struct WAMSub {
    BaseWidget **entries;
    u16 entryCap;
    u16 entryPos;
    u16 vSpace;
    u16 rowSize;
    u16 entryCount;
    u8 unke[2];
    s16 yOff; //vertical offset for menu. default 0. (s16: the ROM loads it with lh)
};

//2d Array of items. used for name entry.
class WidgetArrayMenu: public BaseWidget{
    public:
    WidgetArrayMenu(u16 length);
    ~WidgetArrayMenu();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    u8 AddEntry(BaseWidget* entry);
    u8 RemoveEntry(BaseWidget* entry);
    u32 GetNumber();
};

