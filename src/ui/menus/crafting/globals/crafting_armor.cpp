// =============================================================================
// Global variables that used to be defined in crafting/armor.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   ArmorRecipies at 0x800D7930 (ROM 0xD8530)
// =============================================================================

#include "ui/menus/crafting/armor.h"

ArmorCraftRecipie ArmorRecipies[5]={
    {ItemInd_HideHellhound,ArmorInd_Hellhound,     7,5,0},
    {ItemInd_HideDarkenbat,ArmorInd_Darkenbat,     3,2,0},
    {ItemInd_HideBeast,    ArmorInd_BeastHide,     1,1,0},
    {ItemInd_HideChitlin,  ArmorInd_Scorpion,      5,4,0},
    {ItemInd_HideChitlin,  ArmorInd_ShieldScorpion,4,3,0}
};
