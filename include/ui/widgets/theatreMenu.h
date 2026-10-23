// The theatre menu (watching cinematics again).
// Code: src/ui/menus/title/TheatreMenuControl.cpp, src/ui/menus/title/TheatreMenu.cpp

#pragma once
#include "ui/widgets/Utilities.h"

class TheatreMenu:public WidgetMenu{
    public:
    TheatreMenu();
    ~TheatreMenu();
    void InitMenu();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void AddAvailableCinematics(char* str);
    void LoadOptionStrings();
    u32 GetNumber();
};
struct TMSub{
    WidgetScrollMenu* scroll;
};

BaseWidget* TheatreMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_RightFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_UpFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_DownFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_BFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_AFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget* TheatreMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1);
BaseWidget * choose_cinematic(BaseWidget *w0, BaseWidget *w1);
BaseWidget* TheatreMenu_StartFunc(BaseWidget* w0, BaseWidget* w1);

struct theatreFlag{
    u16 flag;
    u8 cinematic;
    u8 pad;
};