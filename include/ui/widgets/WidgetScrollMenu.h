// Scrolling menus (normal, greyed and fast).
// Code: src/ui/widgets/FastScrollMenu.cpp, src/ui/widgets/ScrollMenuGray.cpp, src/ui/widgets/WidgetScrollMenu.cpp, src/ui/widgets/WSMControl.cpp

#pragma once
#include "ui/widgets/WidgetMenu.h"


class WidgetScrollMenu : public BaseWidget{
public:
WidgetScrollMenu(u16 length);
~WidgetScrollMenu();
Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
u8 Tick();
u32 GetNumber();
u8 Append(BaseWidget* entry);
u8 Remove(BaseWidget* entry);
void SetFlags(u8 f);
};

//unused Scroll Menu child: entries marked with varU8 == 1 are grayed out and skipped
// (no destructor of its own: the ROM's is the one the compiler makes)
class WidgetScrollMenuGray: public WidgetScrollMenu{
    public:
    Color32 grayColor; // at 0x7C
    WidgetScrollMenuGray(u16 length,Color32* colP);
    u8 Tick();
    u8 Append(BaseWidget *w,u8 val);
    void SetHighlight();
    void SetChoice(s16 step); // (s16: sll/sra in the ROM)

};

BaseWidget* WSMG_ScrollUp(BaseWidget* handler, BaseWidget* menu);
BaseWidget* WSMG_ScrollDown(BaseWidget* handler, BaseWidget* menu);
WidgetScrollMenuGray* WSMG_Init(BaseWidget *bw,u16 len,u16 x,u16 y,u16 bx0,u16 by0,u16 bx1,u16 by1,u8 r,u8 g,u8 b,u8 a,u32 setCols,Color32 *col);

class WidgetFastScrollMenu : public BaseWidget{
    public:
    WidgetFastScrollMenu(u16 length);
    ~WidgetFastScrollMenu();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    void AdjustItemsX();
    void Update();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* AFunc();
    u16 GetHeight();
    void SetColors(u8 r,u8 g,u8 b,u8 a,u8 r1,u8 g1,u8 b1,u8 a1,u16 blend); // (blend: lhu in the ROM)
    u8 Append(BaseWidget* entry);
    u32 GetNumber();
};

//scroll menu substruct used by WidgetScrollMenu and WidgetFastScrollMenu
struct WSMSub {
    u8 scrollSpeed; //only used by WidgetCombatScrollMenu
    u8 blendSign; //+/- 1
    u8 reds[2];
    u8 greens[2]; // (offset 4, before blues: Utilities::SetScrollMenuColors stores them so, and the ROM's Tick makes col.G from it)
    u8 blues[2];
    u8 alphas[2];
    u8 blendA;
    u8 blendB;
    Color32 col; //color used for highlighted item.
    u16 XOff;
    s16 yOff;   // (s16: the ROM loads it with lh)
    u16 xTarget; // the scroll offset XOff moves to (the combat menus scroll smoothly)
    u16 yTarget; // the scroll offset yOff moves to (the combat menus scroll smoothly)
    BaseWidget** items;
    u16 maxCount;
    u16 highlight;
    u16 numChoices;
    u8 vSpace;
    u8 flag;
};

BaseWidget* WSM_UpFunc(BaseWidget* caller, BaseWidget* menu);
BaseWidget* WSM_DownFunc(BaseWidget* caller, BaseWidget* menu);
BaseWidget* WSM_AFunc(BaseWidget* caller, BaseWidget* menu);
BaseWidget* WSM_LeftFunc(BaseWidget* caller, BaseWidget* menu);
BaseWidget* WSM_RightFunc(BaseWidget* caller, BaseWidget* menu);