// PORT (U98, tracker Q89; Jeremy's report 2026-12-02-173317: "I feel like we need to reorganize the game and not have key
// items in the inventory. It may be best to honestly have more sections like Key Items, and even Items, Equipment.
// Maybe even splitting up weapons and armor?"): INVENTORY (Options, Controls, the last line): SECTIONS (the default for
// players; a script starts at ORIGINAL, U46g; script word `inventory original|sections`) or ORIGINAL.
//  - The party page's inventory (the pause menu's and a battle's) shows one section at a time: ALL, WEAPONS, ARMOR
//    (armour, shields, helmets, cloaks, gloves, belts, boots, rings, amulets), ITEMS (potions, scrolls, wands, rope and
//    banners, the crafting materials) or KEY ITEMS (keys, letters, maps and the story's other things). U98d (Jeremy
//    2026-12-03: too many lists at one level): a row of tabs over the INVENTORY title (ALL WEAPONS ARMOR ITEMS KEY, the
//    one shown lit); C-up (or a click on a tab) goes to the next; Left / Right go between INVENTORY, SPELLS, SKILLS and
//    STATS as the ROM. (U98 and U98b made each section a page of its own in the Left / Right slide.) The list is made
//    again for the section (WidgetInvShop::PortSetSection).
//  - Every list is grouped in that order (weapons, armour, items, key items last); ORIGINAL keeps the game's order
//    (potions first, then weapons, wands, amulets ... with the keys and the materials last together).
//  - A shop's sell list leaves out the key items it would refuse to buy (a map it buys stays: Jeremy, "it reveals your
//    map and then you can sell it for gold").
// CVar gAmannInvSections (1 SECTIONS). Code: src/port/inv_sections.cpp; InvShop.cpp (the rows, the tabs, the order),
// DollMenuControl.cpp (C-up), mouse_menu.cpp (the tabs clicked).
#pragma once

#include "typedefs.h"

enum PortInvSection : u8 {
    PORT_INV_ALL,
    PORT_INV_WEAPONS,
    PORT_INV_ARMOR,
    PORT_INV_ITEMS,
    PORT_INV_KEY,
    PORT_INV_SECTIONS
};

void Port_InvSectionsSet(bool on);   // the CVar, at start; a script
bool Port_InvSectionsOn();
const char* Port_InvSectionsOptionText();
void Port_InvSectionsOptionFlip();
void Port_InvSectionsSetSaver(void (*saver)(bool on));

// The section an item belongs to (never PORT_INV_ALL).
u8 Port_InvSectionOf(u16 id);
// Does a page of this section show the item? (ALL: everything)
bool Port_InvSectionShows(u8 section, u16 id);
// The page's title (ALL: NULL, the game's INVENTORY picture).
const char* Port_InvSectionTitle(u8 section);
// With SECTIONS on: the item's place in the order (weapons, armour, items, key items); -1 with ORIGINAL (the game's).
int Port_InvSectionRank(u16 id);
// With SECTIONS on, in a shop's sell list: a key item the shop would refuse (its sale price under 2) is left out.
bool Port_InvSectionHideFromSale(u16 id, u32 salePrice);
