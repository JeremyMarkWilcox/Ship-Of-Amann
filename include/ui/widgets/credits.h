// The credits.
// Code: src/ui/menus/title/Credits.cpp

#pragma once

#include "ui/widgets/Utilities.h"
#include "borg/n64Borg.h"
class WidgetCredits: public WidgetMenu {
    public:
    u8 creditState;
    u8 pad7d[3];
    BaseWidget *currChild;
    BaseWidget *THEEND;
    u8 timer;
    u8 fadingIn;   // the current group of names is fading in
    u8 scrollSpeed;
    u8 pad8b;
    Borg12Header *bgm;
    u8 bgmIndex;
    s32 bgmID;
    float BGMVol;
    float SFXVol;
    WidgetCredits();
    ~WidgetCredits();
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);
    u8 Tick();
    void State0();
    void State1();
    void State2();
    void State3();
    BaseWidget* BFunc();
    BaseWidget* AFunc();
    BaseWidget* StartFunc();
    u32 GetNumber();
};

