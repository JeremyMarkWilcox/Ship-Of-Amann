// The journal.
// Code: src/ui/menus/Journal.cpp

#pragma once

#include "ui/widgets/Utilities.h"
#include "ui/widgets/WidgetScrollArrows.h"

int some_char_to_int_parsing(int base,u32 y);

u32 StringToFlag(char* str); // (32-bit: it returns its sum unmasked, and callers mask it)

//Widget used to display journal entries
class Journal : public WidgetMenu{
    public:
    WidgetScrollList *scrollList;
    WidgetBorg8 *arrowU;
    BaseWidget *arrowD;
    WidgetScrollArrows *Arrows;
    WidgetBorg8 *background;
    Journal(s16 newest);
    ~Journal();
    private:
    void InitMenu(s16 newest);
    u8 ShowTriggeredEntry(char* txt);
    void Load(s32 newest);
    u8 Tick();
    BaseWidget* Control(controller_aidyn* cont);
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u32 GetNumber();
    BaseWidget* UpFunc();
    BaseWidget* DownFunc();
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* StartFunc();

};

u8 Journal_FadeIn(BaseWidget* w);
u8 Journal_FadeOut(BaseWidget* w);