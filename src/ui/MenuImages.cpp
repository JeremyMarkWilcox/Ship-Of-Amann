// =============================================================================
// UI: menu icons (which Borg8 image to show for an item, skill or spell)
//
// Looks ids up in the icon tables (ItemIcons, SkillIcons, aspectIcons,
// SchoolIcons, iconDictSpellSymbol; menuImages.h) and returns the Borg8
// index of the icon to draw.
//
// Used by: inventory, shop, spell and skill menus, combat menus.
//
// ROM: 0x45A40-0x45DD0 (Rev 1); yaml name "menuimages"
// Data: the "Using default image" string and GetItemImage's jump table
//   (0x800D0FD0-0x800D103C). The tables themselves are .data (not here yet).
// =============================================================================
// BUILD: menuimages 45a40

#include "globals.h"
#include "ui/menuImages.h"
#include "gameclasses/spells.h"
#include "debug/N64Print.h"

// The icon of an item (a question mark if it has none). Always returns true.
u8 GetItemImage(ItemID id, u32* index) {
    u32 i;
    switch (ITEMIDTYPE(id)) {
        case DB_POTION:
            *index = BORG8_IconItemPotion;
            break;
        case DB_MISC:
        case DB_ARMOR:
        case DB_SHIELD:
        case DB_WEAPON:
        case DB_HELMET:
        case DB_CLOAK:
        case DB_GLOVE:
        case DB_RING:
        case DB_WAND:
        case DB_BELT:
        case DB_BOOTS:
        case DB_SCROLL:
        case DB_KEYITEM:
        case DB_AMULET:
            for (i = 0; i < ItemIconCount; i++) {
                if (ItemIcons[i].key == id) goto found;   // (written this way to match the original: the found code after the default)
            }
            Gsprintf("Using default image for %d\n", id);
            N64PRINT(gGlobals.text);
            *index = BORG8_IconItemUnk;
            break;
        found:
            *index = ItemIcons[i].value;
            return true;
    }
    return true;
}

// The icon of a spell aspect. Returns false if there is none.
u8 getAspectIcon(u16 id, u32* index) {
    for (u16 i = 0; i < aspectIconCount; i++) {
        if (id == aspectIcons[i].key) {
            *index = aspectIcons[i].value;
            return true;
        }
    }
    return false;
}

// The icon of a magic school. Returns false if there is none.
u8 getSchoolIcon(u16 id, u32* index) {
    for (u16 i = 0; i < SchoolIconCount; i++) {
        if (id == SchoolIcons[i].key) {
            *index = SchoolIcons[i].value;
            return true;
        }
    }
    return false;
}

// The symbol icon of a spell. Returns false if there is none.
u8 GetSpellIcon(ItemID id, u32* index) {
    u16 symbol = 0;
    if (ITEMIDTYPE(id) == DB_SPELL) symbol = gSpellDBp->GetIcon(id);
    for (u32 i = 0; i < iconDictSpellSymbolCount; i++) {
        if (symbol == iconDictSpellSymbol[i].key) {
            *index = iconDictSpellSymbol[i].value;
            return true;
        }
    }
    return false;
}

// A spell's three icons: aspect (only set for solar and lunar spells),
// school and symbol. Returns false if the school or symbol has none.
u8 GetSpellIcons(ItemID id, u32* aspect, u32* school, u32* type) {
    u8 ind = GETINDEX(id);
    u8 spellAspect = gSpellDBp->spells[ind].Aspect;
    if (spellAspect == 3) {
        // written this way to match the original: the barrier keeps the ROM's jump to the
        // shared store (GCC would fold the test into a branch straight to it)
        COMPILER_BARRIER();
        *aspect = BORG8_IconAsSolar;
    }
    else if (spellAspect == 4) *aspect = BORG8_IconAsLunar;
    if (getSchoolIcon(gSpellDBp->spells[ind].school, school) == false) return false;
    return GetSpellIcon(id, type) != false;
}

// The icon of a skill. Returns false if there is none.
u8 GetSkillIcons(ItemID id, u32* index) {
    for (u16 i = 0; i < SkillIconCount; i++) {
        if (id == SkillIcons[i].key) {
            *index = SkillIcons[i].value;
            return true;
        }
    }
    return false;
}
