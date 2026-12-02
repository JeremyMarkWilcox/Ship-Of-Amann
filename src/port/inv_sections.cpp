// PORT (U98, Q89): the inventory's sections. See include/port/inv_sections.h.
#include "port/inv_sections.h"
#include "port/port_log.h"
#include "gameclasses/itemIDList.h"

namespace {
bool sOn = false;
void (*sSaver)(bool) = nullptr;

// The crafting materials among the DB_MISC items (the rest of DB_MISC is the story's: letters, maps, Amaranth,
// Rabisat's Asp, the Sapphire, Cradawgh's Body)
bool Material(u16 id) {
    switch (id) {
        case Item_Spice: case Item_Herb: case Item_Gemstone: case Item_Sulphur:
        case Item_HellhoundHide: case Item_DarkenbatHide: case Item_BeastHide: case Item_Chitlin:
        case Item_Exp2: case Item_Exp3: case Item_Exp4: case Item_Exp5:
            return true;
    }
    return false;
}
} // namespace

void Port_InvSectionsSet(bool on) { sOn = on; }
bool Port_InvSectionsOn() { return sOn; }
const char* Port_InvSectionsOptionText() { return sOn ? "INVENTORY: SECTIONS" : "INVENTORY: ORIGINAL"; }
void Port_InvSectionsOptionFlip() {
    sOn = !sOn;
    if (sSaver) sSaver(sOn);
    Port_Log("options: inventory %s", sOn ? "sections" : "original");
}
void Port_InvSectionsSetSaver(void (*saver)(bool)) { sSaver = saver; }

u8 Port_InvSectionOf(u16 id) {
    switch (ITEMIDTYPE(id)) {
        case DB_WEAPON:
            return PORT_INV_WEAPONS;
        case DB_ARMOR: case DB_SHIELD: case DB_HELMET: case DB_CLOAK: case DB_GLOVE: case DB_RING: case DB_BELT:
        case DB_BOOTS: case DB_AMULET:
            return PORT_INV_ARMOR;
        case DB_POTION: case DB_SCROLL: case DB_WAND:
            return PORT_INV_ITEMS;
        case DB_MISC:
            return Material(id) ? PORT_INV_ITEMS : PORT_INV_KEY;
        default:   // DB_KEYITEM (and anything else)
            return PORT_INV_KEY;
    }
}

bool Port_InvSectionShows(u8 section, u16 id) {
    return section == PORT_INV_ALL || Port_InvSectionOf(id) == section;
}

const char* Port_InvSectionTitle(u8 section) {
    switch (section) {
        case PORT_INV_WEAPONS: return "WEAPONS";
        case PORT_INV_ARMOR: return "ARMOR";
        case PORT_INV_ITEMS: return "ITEMS";
        case PORT_INV_KEY: return "KEY ITEMS";
    }
    return nullptr;
}

int Port_InvSectionRank(u16 id) {
    if (!sOn) return -1;
    // within a section the game's types in a fixed order: armour from the body out, then the jewellery; items:
    // potions, scrolls, wands, then the materials
    static const u8 kOrder[] = {DB_WEAPON, DB_ARMOR, DB_SHIELD, DB_HELMET, DB_CLOAK, DB_GLOVE, DB_BELT, DB_BOOTS,
                                DB_RING, DB_AMULET, DB_POTION, DB_SCROLL, DB_WAND, DB_MISC, DB_KEYITEM};
    u8 type = ITEMIDTYPE(id);
    int at = (int)sizeof(kOrder);
    for (int i = 0; i < (int)sizeof(kOrder); i++)
        if (kOrder[i] == type) at = i;
    return Port_InvSectionOf(id) * 32 + at;
}

bool Port_InvSectionHideFromSale(u16 id, u32 salePrice) {
    return sOn && Port_InvSectionOf(id) == PORT_INV_KEY && salePrice < 2;
}
