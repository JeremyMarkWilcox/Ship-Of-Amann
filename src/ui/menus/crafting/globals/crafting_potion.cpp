// =============================================================================
// Global variables that used to be defined in crafting/potion.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   potionRecipies at 0x800D7950 (ROM 0xD8550)
// =============================================================================

#include "ui/menus/crafting/potion.h"

potionRecipie potionRecipies[15]={
    {POTION_FIRE,     1,0,2,1,2, 0},
    {POTION_INFERNO,  3,0,3,4,6, 0},
    {POTION_SLEEP,    3,3,0,5,10,0},
    {POTION_ACID,     2,0,3,5,10,0},
    {POTION_HEALING,  0,3,0,1,2, 0},
    {POTION_STAMINA,  0,2,0,5,1, 0},
    {POTION_CURING,   2,3,0,3,6, 0},
    {POTION_ANTIDOTE, 3,2,0,3,4, 0},
    {POTION_STRENGTH, 0,2,2,2,4, 0},
    {POTION_DEXTERITY,2,2,0,2,4, 0},
    {POTION_CLARITY,  3,0,0,3,5, 0},
    {POTION_CHARISMA, 2,1,1,2,4, 0},
    {POTION_DEFENCE,  0,0,2,2,5, 0},
    {POTION_STEALTH,  2,3,0,2,4, 0},
    {POTION_RESTORE,  2,0,2,3,10,0}
};
