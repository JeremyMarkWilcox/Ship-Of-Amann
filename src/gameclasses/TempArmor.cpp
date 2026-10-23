// =============================================================================
// Game classes: armor instances
//
// An ArmorInstance is one piece of armor or one shield a character owns (an
// item instance plus its defence values). make_temp_armor_3 fills one in from
// the armor database.
//
// Used by: characters (equipping armor), inventory, shops.
//
// ROM: 0x6EB90-0x6EC40 (Rev 1); yaml name "gameclasses/tempArmor"
// =============================================================================
// BUILD: gameclasses/tempArmor 6eb90

#include "globals.h"
#include "gameclasses/itemInstances.h"
#include "data/armordb.h"

// Set `armor` up as a new piece of armor `id`.
void make_temp_armor_3(ArmorInstance* armor, ItemID id) {
    make_temp_item((GearInstance*)armor, id);
    ArmorRam* data = &gArmorDBp->Armor[GETINDEX(id)];
    armor->rom0x1d = data->rom0x1d;
    armor->DEF = data->defence;
    armor->Protect = data->protection;
    armor->dex = data->dex;
    armor->stealth = data->stealth;
}

// Remove the armor's spell effects (the same as for weapons).
void ArmorInstance_ClearEffect(ArmorInstance* armor) {
    clear_weapon_effects((WeaponInstance*)armor);
}
