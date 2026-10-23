// =============================================================================
// Combat: potion effect hooks
//
// Small entry points between the combat code and the spell visuals: starting a
// potion's visual effect on an actor, and two pass-throughs to the spell
// visual code. The rest are empty leftovers.
//
// Used by: the combat entity code (drinking a potion), the combat loop
// (gametrek), encounters.
//
// ROM: 0x8B550-0x8B5C0 (Rev 1); yaml name "combat/potionEffect"
// =============================================================================
// BUILD: combat/potionEffect 8b550

#include "globals.h"
#include "combat/Visuals.h"

// Does nothing.
void NOOP_800941E0(){}

// Starts the visual effect of `potion` on an actor.
u16 InitPotionEffect(playerData *actor,u32 potion){
  return SpellVisuals_InitEffect(actor,potion);
}

// Draws nothing: hands the display list back unchanged.
Gfx * ret_a0_80094204(Gfx *g, s16 delta){return g;}

// Passes on to the spell visual code.
void EndPotionVisuals(int index){EndCastVisuals(index);}

// Passes on to the spell visual code for an actor.
void PotionVisualsStopFollowing(playerData *actor){StopFollowingActor(actor);}

// Does nothing.
void NOOP_80094244(){}
