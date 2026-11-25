// The item detail window.
// Code: src/ui/menus/party/ItemDetail.cpp

#pragma once

#include "ui/widgets/WidgetMenu.h"
#include "ui/widgets/WidgetClipText.h"
#include "gameclasses/itemInstances.h"
#include "gameclasses/CharSkills.h"

struct CharStats_s;

//displays item details. has  many different constructors for each type.
class WidgetItemDetail :public WidgetMenu{
    public:
    u16 bottom;
    // PORT (Q41): opened by the right mouse button: stays open until a second right click or B (else, as shipped,
    // until C-down is let go). portMouse: 0 not decided yet, 1 the mouse, 2 held as shipped; portClicks: the presses then
    u8 portMouse = 0;
    u32 portClicks = 0;
    WidgetClipText* AddLeftText(char* txt);
    WidgetClipText* AddRightText(char* txt);
    WidgetItemDetail(ItemInstance* item);
    WidgetItemDetail(SpellInstance* spel);
    WidgetItemDetail(CharStats_s* stats, u16 stat);
    WidgetItemDetail(CharSkills* sk,u16 type);
    WidgetItemDetail(WeaponInstance* wep);
    WidgetItemDetail(ArmorInstance* arm);
    WidgetItemDetail(GearInstance* gear);

    void SidePopup();
    void PrintNameIcon(char* txt);
    void PrintWeaponType(char* txt);
    void PrintAspect(u8 asp);
    void PrintStrReq(u8 str);
    void PrintBaseHit(u8 hit);
    void PrintDamage(u8 dmg);
    void PrintStatMod(StatMod* mod);
    void PrintSkillInfo(StatMod* mod);
    void PrintMagicInfo(u8* spell);
    void PrintEnchantment(SpellCharges* ench);
    void PrintResistance(ElemResist* resist);
    // PORT (Q35, port/gear_compare.h): the member's numbers now (with the item), built upwards from `floor` down to
    // no higher than `contentEnd` (the item's own lines end there): lines that don't fit are left out
    void PortGearCompare(ItemInstance* item, u16 contentEnd, u16 floor);

    Gfx* Render(Gfx*g,s16 x0,s16 y0,s16 x1,s16 y1);
    u8 Tick();
    BaseWidget* Control(controller_aidyn* cont);
    u32 GetNumber() { return WidgetN_Other; }

};
#define PrintPlus(x,buff)\
  if(x>0) sprintf(buff,"(+%d)",x);\
  else sprintf(buff,"(%d)",x)

#define PrintPlus2(x,buff)\
  if(x) sprintf(buff,"(+%d)",x);\
  else sprintf(buff,"(%d)",x)


//maybe method?
void WidgetMenuPopup(BaseWidget* w);

u8 widget_left_side_fade_in(BaseWidget* w);
u8 widget_left_side_fade_out(BaseWidget* w);