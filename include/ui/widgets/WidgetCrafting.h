// The crafting menus: healer, potions and armor.
// Code: src/ui/menus/crafting/HealerMenu.cpp, src/ui/menus/crafting/Crafting.cpp, src/ui/menus/crafting/PotionCraft.cpp, src/ui/menus/crafting/ArmorCraft.cpp

#pragma once
#include "ui/widgets/Utilities.h"
#include "gameclasses/entity.h"

//Base class for crafting menus
class WidgetCrafting : public WidgetMenu{
    public:
    u32 partyIndex;
    WidgetScrollMenu *scrollMenu;
    WidgetCrafting(u32 partyind);
    // (no destructor of its own: the ROM's ~WidgetCrafting is the one the compiler
    // makes, which calls ~WidgetMenu and sets no vtable pointer)
    u8 Tick();
    Gfx* Render(Gfx*g,s16 x0,s16 y0,s16 x1,s16 y1);
    BaseWidget *BFunc();
    BaseWidget *UpFunc();
    BaseWidget *DownFunc();
    void TextPopup(char* txt);
};

//class for potion crafting menu
class WidgetPotionCraft: public WidgetCrafting{
    public:
    WidgetPotionCraft(u32 partyind);
    BaseWidget *AFunc();
    BaseWidget *CDownFunc();
    char* FailString(u8 potion);
    char* CraftedString(u8 potion);
    char* NotEnoughString(u8 potion);

};

class WidgetMenuHealer: public WidgetCrafting{
    public:
    BaseWidget* textBox;
    WidgetMenuHealer(u32 partyind);
    BaseWidget *AFunc();
    BaseWidget *BFunc();
    void LayOnHands();
    void HealWithHerbs();
    void Restore();
    void ShowHealedMember(CharSheet* chara,u32 var,buttonFunc func);
    void HealingFunc2(u16 stat,u8 member);  // u16/u16 below: the button callbacks pass varU16 unmasked
    void ClearText();
    void PrintHealing(u16 member);
    void PrintHerbHealing(u16 member);
    void PrintRestore(u32 member);
    void PrintStat(u32 stat,u32 member);
    // (no destructor of its own, like WidgetCrafting)
};

class WidgetArmorCraft: public WidgetCrafting{
    public:
    WidgetArmorCraft(u32 partyind);
    BaseWidget *AFunc();
    BaseWidget *CDownFunc();

};
