// Armor crafting recipes.
// Code: src/ui/menus/crafting/ArmorCraft.cpp

#pragma once

#include "ui/widgets/WidgetCrafting.h"
#include "data/armordb.h"

struct ArmorCraftRecipie {
    u16 item; //Item Ram index
    u8 armor; //Armor ram index
    u8 stam; //Hp used
    u8 Mechanic; //Mechanic skill needed
    u8 pad; //alignment?
};

extern ArmorCraftRecipie ArmorRecipies[5];

void makeArmorMenu(u32 member);   // open the armour menu for party member `member`
bool CanMakeArmor(u32 member);    // can `member` make any armour now?
