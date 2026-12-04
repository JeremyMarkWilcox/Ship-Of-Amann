// PORT (U98, tracker Q89; Jeremy's report 2026-12-02-173317: "I feel like we need to reorganize the game and not have key
// items in the inventory. It may be best to honestly have more sections like Key Items, and even Items, Equipment.
// Maybe even splitting up weapons and armor?"): INVENTORY (Options, Controls, the last line): SECTIONS (the default for
// players; a script starts at ORIGINAL, U46g; script word `inventory original|sections`) or ORIGINAL.
//  - The party page's inventory becomes five pages: Right from ALL slides to WEAPONS, ARMOR, ITEMS, KEY ITEMS, then the
//    stats, skills and spells (U98b, Jeremy 2026-12-03); Left from ALL to the spells, as the ROM. ALL, WEAPONS, ARMOR
//    (armour, shields, helmets, cloaks, gloves, belts, boots, rings, amulets), ITEMS (potions, scrolls, wands, rope and
//    banners, the crafting materials) and KEY ITEMS (keys, letters, maps and the story's other things). Jeremy chose
//    pages over a button that cycles them: more presses, easier to understand. Each page is made again from the party
//    as it slides in (what was done on another page shows).
//  - Every list is grouped in that order (weapons, armour, items, key items last); ORIGINAL keeps the game's order
//    (potions first, then weapons, wands, amulets ... with the keys and the materials last together).
//  - A shop's sell list leaves out the key items it would refuse to buy (a map it buys stays: Jeremy, "it reveals your
//    map and then you can sell it for gold").
// CVar gAmannInvSections (1 SECTIONS). Code: src/port/inv_sections.cpp; DollMenuLists.cpp (the pages), InvShop.cpp
// (each page's rows, its title, the order).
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
