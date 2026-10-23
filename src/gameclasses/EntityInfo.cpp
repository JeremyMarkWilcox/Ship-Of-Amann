// =============================================================================
// Game classes: a character's experience and basic info (CharExp)
//
// CharExp holds a character's experience points (total, and what is left to
// spend on training), magic school, base protection and damage, and flags
// (true name, heavy, solar or lunar aspect). Init() sets it up from the
// entity database.
//
// Used by: characters (entity), party, training, the stat menus.
//
// ROM: 0x732C0-0x73390 (Rev 1); yaml name "gameclasses/entityInfo"
// =============================================================================
// BUILD: gameclasses/entityInfo 732c0

#include "globals.h"
#include "gameclasses/entity.h"
#include "game/eventFlag.h"

// Set up the info of entity `id`.
void CharExp::Init(ItemID id) {
    u8 index = GETINDEX(id);
    EntityRAM* entity = gEntityDB->entities + index;
    rom0x2b = entity->rom0x2b;   // (seems unused)
    school = entity->School;
    protection = entity->BaseProtect;
    damage = entity->BaseDamage;
    total = 0;
    spending = 0;
    flags = entity->flags;
    if (entity->aspect == ASPECT_SOLAR) flags |= CHAR_IsSolar;
    // Alaron gets his true name after the second cinematic
    if (index == EntInd_Alaron && getEventFlag(FLAG_Cinematic2)) flags |= CHAR_TrueName;
}

// Solar or lunar?
u8 CharExp::GetAspect() {
    if (flags & CHAR_IsSolar) return ASPECT_SOLAR;
    return ASPECT_LUNAR;
}
