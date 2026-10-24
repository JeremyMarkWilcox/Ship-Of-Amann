// Text with a shadow.
// Code: src/ui/widgets/WidgetShadowText.cpp

#pragma once
#include "ui/widgets/BaseWidget.h"

struct WSTSub {
    char *txt;
    u16 len; //not initally set, but used in ChangeText()
    vec2f scale;
    s16 clipLeft;    // the text is cut off left of this x (was X)
    s16 clipRight;   // and right of this x (was Y)
    s16 shadowX;     // the shadow's offset from the text (was XOff)
    s16 shadowY;     // (was YOff)
    Color32 shadowCol;   // the shadow's colour (was col)
    u32 hasShadow;
};
//Text Class used during dialoug scenes. has Drop shadow.
class WidgetShadowText : public BaseWidget{
    public:
    WidgetShadowText(const char* str, u16 len);
    ~WidgetShadowText();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u16 GetWidth();
    u16 GetHeight();
    u8 Tick();
    u8 ChangeText(char* txt, s32 grow);   // (grow is an int in the ROM: not masked)
    u32 GetNumber();
};

