// PORT (Q35): GEAR COMPARE (the enhancement row PORT_ENH_GEAR_COMPARE, `gear-compare`). The item panel (C-down on a
// weapon, armour, shield or gear; the party menu and the shops) also shows, for the member picked, his numbers now and
// (with the item), green better, red worse, in the game's own "now (with)" style of the armour lines; whether he can
// equip it (or why not), and who else in the party can. Code: src/port/gear_compare.cpp
// (WidgetItemDetail::PortGearCompare, called at the end of the three item panels in ItemDetail.cpp).
#pragma once

#include "typedefs.h"

struct CharSheet;
class ItemInstance;

// Why `chara` can't equip `item` (the game's own checks, nothing equipped): NULL if he can, else a short reason
// written into `buf` (at least 32 bytes): "Needs STR 18", "No Sword skill", "Wrong aspect", "Two rings worn", ...
const char* Port_GearWhyNot(CharSheet* chara, ItemInstance* item, char* buf);
// The party member wearing the item the panel is opened on (its list row's portrait: WidgetInvShop::CDownFunc sets
// it for the panel it makes, the panel being built on a copy of the item), 0xFF for an item in the pack or a shop's.
extern u8 gPortGearOwner;
