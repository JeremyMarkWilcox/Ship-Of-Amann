// Potion crafting (alchemy) recipes.
// Code: src/ui/menus/crafting/PotionCraft.cpp

#pragma once

#include "ui/widgets/WidgetCrafting.h"

struct potionRecipie {
    u8 ID;
    u8 spice;
    u8 herb;
    u8 gemstone;
    u8 alchemist;
    u8 unk; // non-zero, unknown/unused
    u8 minCheck; // the lowest skill-check result that still makes the potion (0 in every recipe)
};

extern potionRecipie potionRecipies[15];

void makePotionMenu(u32 partyInd);
potionRecipie* get_potion_recipie(u8 ind);
u8 check_potion_ingredient(u8 q, u16 ind); // u8, not bool: check_potion_ingredients converts its result (sltu)
bool check_potion_ingredients(potionRecipie* rec);
