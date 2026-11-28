// The text input menu (naming).
// Code: src/ui/menus/InputMenu.cpp, src/ui/menus/InputMenuController.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/WidgetArrayMenu.h"
#include "ui/widgets/WidgetBorg8.h"

struct InputWidgetSubStruct {
    WidgetArrayMenu *arrayMenu;
    char *output;
    char *entry;
    BaseWidget *cursor;
    u8 entryIndex;
};

class InputMenu: public WidgetMenu{
    public:
    s16 pulseStep; // how fast the text colour pulses (+5 or -5 per frame)
    InputMenu(char* name);
    ~InputMenu();
    void InitMenu(char* name);
    void SetCurrentName(char* name);
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    u32 GetNumber();
    void PortMouseKey(u16 key);   // PORT (B95): the mouse points at a key (as the D-pad to it: the cursor and the letter typed)
    BaseWidget* portBack = nullptr;   // PORT (U62, U63): a white "BACK" under the keys (B, or a click on it, leaves the box)
};

BaseWidget* InputMenu_LeftButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_RightButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_UpButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_DownButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_AButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_BButton(BaseWidget* caller, BaseWidget* menu);
BaseWidget* InputMenu_StartButton(BaseWidget* caller, BaseWidget* menu);

#define IMNameLength 10

// Center the cursor square on the selected key (the halves are u16 in the ROM).
#define UpdateCursorPos(IMSub,AMSub)\
  IMSub->cursor->SetCoords(\
  (AMSub->entries[AMSub->entryPos]->posX + (u16)(AMSub->entries[AMSub->entryPos]->GetWidth() >> 1) - (u16)(IMSub->cursor->GetWidth() >> 1)),\
  (AMSub->entries[AMSub->entryPos]->posY + (u16)(AMSub->entries[AMSub->entryPos]->GetHeight() >> 1) - (u16)(IMSub->cursor->GetHeight() >> 1)))