// The combat spell and item menus.
// Code: src/combat/ui/CombatSkills.cpp, src/combat/ui/CombatItems.cpp, src/combat/ui/CombatScrollMenu.cpp

#pragma once

#include "ui/widgets/WidgetChoiceDia.h"
#include "ui/widgets/widgetGroup.h"
#include "gameclasses/entity.h"
class WidgetScrollArrows;

//lists spells, heal methods and troubadour party member can do.
class WidgetCombatSkills: public WidgetChoiceDia{
  public:
  WidgetScrollArrows* arrows;
    WidgetCombatSkills(u8 *spells,s32 troub,s32 hands,s32 herbs); // (s32: InitCombatSkillsMenu passes them unconverted)
  ~WidgetCombatSkills();
  BaseWidget* AFunc();
  BaseWidget* BFunc();
};
struct CombatMenuSpell{
    SpellInstance* spellP;
    u32 index;
};
WidgetCombatSkills* InitCombatSkillsMenu(u8 *spells,s32 troub,s32 hands,s32 herbs); // (s32: combat_menu_C_down passes them unconverted)
WidgetGroup * char_func_icon(const char* str, BaseWidget::buttonFunc AFunc, u16 index16, u8 index8, Color32 *col, u32 borg8, u16 height);
u16 MaxWidgetWidth(BaseWidget *w,u16 wMax);
int find_char_in_party(CharSheet *chara);
void init_combatSkillValues();
BaseWidget * CombatSkills_SpellChosen(BaseWidget *w0,BaseWidget *w1);
BaseWidget * Troubador_perform(BaseWidget *w0,BaseWidget *w1);
BaseWidget * combat_layOnHands(BaseWidget *w0,BaseWidget *w1);
BaseWidget * combat_healWithHerbs(BaseWidget *w0,BaseWidget *w1);
int CombatSortItemsByName(CombatMenuSpell *a, CombatMenuSpell *b);
int GetUsableSpells(u8 *usable, CombatMenuSpell *out, CharSheet *chara);


//used to show Item with enchantements and potions usable in battle
class WidgetCombatItems: public WidgetChoiceDia{
  public:
  WidgetScrollArrows* arrows;
  WidgetCombatItems(s32 showWeapon,s32 showShield,s32 ShowArmor,u8 *gear,s32 *potions);
  ~WidgetCombatItems();
  BaseWidget* AFunc();
  BaseWidget* BFunc();
  u16 AddItem(ItemInstance *item,buttonFunc UseFunc,u16 slotType,u8 slot,u16 wMax,u16 iconSize);
};

WidgetCombatItems* LoadCombatItems(s32 showWeapon,s32 showShield,s32 ShowArmor,u8 *gear,s32 *potions);
void init_combatItemValues();
BaseWidget * CombatItems_PotionChosen(BaseWidget *w0,BaseWidget *w1);
BaseWidget * CombatItems_ItemChosen(BaseWidget *w0,BaseWidget *w1);

class WidgetCombatScrollMenu:public WidgetScrollMenu{
  public:
  WidgetCombatScrollMenu(u8 choices);
    u8 Tick();
    Gfx * Render(Gfx *g,s16 x0,s16 y0,s16 x1,s16 y1);
    ~WidgetCombatScrollMenu();
};

BaseWidget * WCSM_UpFunc(BaseWidget *w0,BaseWidget *w1);
BaseWidget * WCSM_DownFunc(BaseWidget *w0,BaseWidget *w1);
void BlendColors(Color32 from,Color32 to,Color32 *out,float t); // (was FUN_8002ef0c)
