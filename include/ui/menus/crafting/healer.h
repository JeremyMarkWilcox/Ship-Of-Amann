// The healer menu.
// Code: src/ui/menus/crafting/HealerMenu.cpp

#pragma once

#include "ui/widgets/WidgetCrafting.h"

extern WidgetMenuHealer* gHealerWidget;

u8 MakeHealerMenu(u32 partyInd);  // returns AddWidget's result
BaseWidget* WidgetMenuHealer_LayOnHands(BaseWidget* w0, BaseWidget* w1);
BaseWidget* WidgetMenuHealer_AFuncHerbs(BaseWidget* w0, BaseWidget* w1);
BaseWidget* WidgetMenuHealer_Restore(BaseWidget* w0, BaseWidget* w1);
BaseWidget* WidgetMenuHealer_LayOnHands2(BaseWidget* w0, BaseWidget* w1);
BaseWidget* WidgetMenuHealer_AFuncHerbs2(BaseWidget* w0, BaseWidget* w1);
BaseWidget* WidgetMenuHealer_HealingFunc2(BaseWidget* w0, BaseWidget* w1);
