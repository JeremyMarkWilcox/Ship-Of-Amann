// A text widget.
// Code: src/ui/widgets/WidgetText.cpp

#pragma once

#include "ui/widgets/BaseWidget.h"
#include "lib/stringN64.h"

class WidgetText : public BaseWidget{
    public:
    WidgetText(const char* str = NULL, u16 len = 400);   // (defaults: WidgetBufferedMenu's member texts are made with (NULL, 400))
    ~WidgetText();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u16 GetWidth();
    u16 GetHeight();
    u8 Tick();
    u8 Modify(char *newStr, s32 grow);   // (grow is an int in the ROM: not masked)
    u32 GetNumber();
};
struct widgetTextSubstruct{
    char* str;
    u16 len;
    vec2f scale;
};
//New widgetText with default length
#define WText(txt) new WidgetText(txt,400)
//New widgetText with calculated length
#define WTextSafe(txt) new WidgetText(txt,strlen(txt)+1)