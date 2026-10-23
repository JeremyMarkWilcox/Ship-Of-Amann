// A menu prompt (a short message with a button).
// Code: src/ui/menus/MenuPrompt.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"

//used for "first potion/spell" prompts
class WidgetMenuPrompt:public WidgetMenu{
    public:
    WidgetMenuPrompt(char *str,s32 x,s32 y,u8 r,u8 g,u8 b,u8 a);
    BaseWidget* AFunc();
    BaseWidget* BFunc();
    BaseWidget* StartFunc();
    BaseWidget* Close();
};