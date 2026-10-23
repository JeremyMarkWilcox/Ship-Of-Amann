// The widget handler: the list of open widgets that are run and drawn each frame.
// Code: src/ui/widgets/WidgetHandler.cpp

#pragma once

#include "ui/widgets/BaseWidget.h"
#include "borg/allocQueue.h"

class WidgetHandler{
    public:
    BaseWidget* head;
    BaseWidget* tail;
    u8 Init(FontStruct* font);
    ~WidgetHandler();   // (was Free(u32): the ROM's code is a destructor, delete if in_chrg & 1)
    u8 Tick(u8 frames);
    u8 StopWidget(BaseWidget* w);
    BaseWidget * Control(ControllerFull *input);
    u8 AddWidget(BaseWidget *w);
    BaseWidget * RemoveWidget();
    BaseWidget * GetTail();
    u8 FreeWidget(BaseWidget *w);
    Gfx* Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1);   // (s16: the ROM sign-extends the bounds)
};
extern QueueStructA*queue_struct_pointer;
extern FontStruct* gWidgetHandlerFont;   // the font Init was given (PTR_800f36e0)
#define WHANDLE gGlobals.scene.widgetHandler