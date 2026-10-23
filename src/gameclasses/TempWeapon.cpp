// =============================================================================
// Game classes: weapon instances
//
// A WeaponInstance is one weapon a character owns (an item instance plus its
// combat values). createTempWeapon fills one in from the weapon database.
// isBreathSpitOrSpikes tells if a weapon is a natural ranged attack.
//
// Used by: characters (equipping weapons), combat, inventory, shops.
//
// ROM: 0x7C1A0-0x7C2D0 (Rev 1); yaml name "gameclasses/tempWeapon"
// =============================================================================
// BUILD: gameclasses/tempWeapon 7c1a0

#include "globals.h"
#include "data/weapondb.h"
#include "gameclasses/CharSkills.h"
#include "gameclasses/itemInstances.h"

// Set `weapon` up as a new weapon `id`.
void createTempWeapon(WeaponInstance* weapon, ItemID id) {
    make_temp_item((GearInstance*)weapon, id);
    weapon->base.id = id;   // (set again; Rev 1 has this line)
    WeaponRam* data = &gWeaponsDB->weapons[GETINDEX(id)];
    weapon->weaponType = data->wepClass;
    weapon->hit = data->Hit;
    weapon->damage = data->damage;
    weapon->range = data->Range;
    weapon->animation = data->Animation;
    weapon->element = data->element;
    weapon->reqStr = data->ReqSTR;
}

// Remove the weapon's spell effects.
void passto_clear_weapon_effects(WeaponInstance* weapon) {
    clear_weapon_effects(weapon);
}

// Is this a breath or spit attack, the Spikes, or a weapon with no range?
bool isBreathSpitOrSpikes(WeaponInstance* weapon) {
    u8 index = GETINDEX(weapon->base.id);
    bool result = false;
    if (weapon->range == 0 || weapon->weaponType == WEAPON_Breath || weapon->weaponType == WEAPON_Spit ||
        index == WeaponInd_Spikes)
        result = true;
    return result;
}
