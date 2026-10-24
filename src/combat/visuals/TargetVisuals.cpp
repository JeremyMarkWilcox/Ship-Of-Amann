// =============================================================================
// Combat: target highlight
//
// While the player chooses a target, every entity that can be targeted
// pulses between dark and light (its actor colour follows |sin(t)|). When it
// stops being a target, its colour goes back to normal.
//
// Used by: the combat loop (Init / Render each frame / Free).
//
// The global gCombatTargetVisuals belongs to this file but stays in the data
// block for now.
//
// ROM: 0x8A2B0-0x8A600 (Rev 1); yaml name "combat/targetVisuals"
// BUILD: combat/targetVisuals 8a2b0   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/Visuals.h"

#define FILENAME "./src/combattargetvisuals.cpp"

CombatTargetVisualsHandler gCombatTargetVisuals;  // PORT: was extern (N64 data block). TODO(A3): initial values from ROM 0xE3DE0

// 3 degrees in radians: how far the pulse moves per frame
#define ThreeDegToRad 0.0523599f

// Combat entity number i (through a local pointer, which gives the ROM's
// base + offset order).
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// One entry per combat entity, all off.
void CombatTargetVisuals::Init(void) {
  CLEAR(&gCombatTargetVisuals);
  gCombatTargetVisuals.entCount = gCombatP->EntCount;
  ALLOCS(gCombatTargetVisuals.pointer,gCombatTargetVisuals.entCount*sizeof(CombatTargetVisual),128);
  N64memset(gCombatTargetVisuals.pointer,0,gCombatTargetVisuals.entCount*sizeof(CombatTargetVisual));
  for (u32 i=0;i<gCombatTargetVisuals.entCount;i++){
    CombatTargetVisual *entry = &gCombatTargetVisuals.pointer[i];
    entry->byte0x5 = 0;
    entry->playerdat_ = NULL;
  }
}



// Pulses the entities in the current target list (spell targets if
// spellTargets, else attack targets); resets the ones that left it.
void CombatTargetVisuals::Render(u8 spellTargets,s32 delta) {
  int *list;
  float gray;

  if (spellTargets == 0) list = gCombatP->substruct2[0].chosen;
  else if (spellTargets == 1) list = gCombatP->substruct2[1].chosen;
  else list = NULL;
  for (u32 i=0;i<gCombatTargetVisuals.entCount;i++){
    int *targets = &list[i];
    CombatTargetVisual *entry = gCombatTargetVisuals.pointer + i;
    if (*targets != 0) {
      if (!entry->byte0x5) {
        entry->byte0x5 = true;
        entry->time = 0;
      }
      if (__sinf((float)entry->time * ThreeDegToRad) < 0.0f)
        gray = -__sinf((float)entry->time * ThreeDegToRad);
      else gray = __sinf((float)entry->time * ThreeDegToRad);
      entry->playerdat_ = gGlobals.combatActors[CombatEnt(i)->index];
      if (entry->playerdat_) FadeTintTo(entry->playerdat_,1.0,gray,gray,gray);
      entry->time += delta;
    }
    else if (entry->byte0x5 == true) {
      entry->byte0x5 = false;
      CombatEntity *ent = CombatEnt(i);
      if ((ent) && (!ent->Flag6()) && (!Entity::isDead(ent->charSheetP))) {
        entry->playerdat_ = gGlobals.combatActors[CombatEnt(i)->index];
        if (entry->playerdat_) FadeTintOut(entry->playerdat_,0.0);
      }
    }
  }
}





// Frees the entries.
void CombatTargetVisuals::Free(void) {
  N64memset(gCombatTargetVisuals.pointer,0,gCombatTargetVisuals.entCount*sizeof(CombatTargetVisual));
  HFREE(gCombatTargetVisuals.pointer,230);
  CLEAR(&gCombatTargetVisuals);
}
