// =============================================================================
// Combat: spell target marker
//
// The ring drawn on the ground where an area spell will land. It is a Borg5
// scene, scaled to the spell's range and dropped onto the map's surface under
// the chosen point.
//
// Used by: the combat loop (Init / Tick each frame while aiming / Free).
//
// The globals gCombatSpellMarker and CombatCurrentEnt_Y belong to this file but
// stay in the data block for now.
//
// ROM: 0x8B5C0-0x8B890 (Rev 1); yaml name "combat/spellMarker"
// =============================================================================
// BUILD: combat/spellMarker 8b5c0

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/SpellMarker.h"

// Draws a scene with the given rotation, position, scale, alpha and colour.
Gfx * CombatSpellMarker::Render(Gfx *g,SceneData *scene,vec3f *rotate,vec3f *pos,vec3f *scale,u8 alpha,u32 col){
  Scene::MatrixARotate(scene,rotate->x,rotate->y,rotate->z);
  Scene::MatrixASetPos(scene,pos->x,pos->y,pos->z);
  Scene::MatrixANormalizeScale(scene,scale->x,scale->y,scale->z);
  SetSceneColors(scene,alpha,0,col);
  return BorgAnimDrawScene(g,scene);
}

// Forgets the marker scene and starts at the acting actor's height.
void CombatSpellMarker::Init(void){
  gCombatSpellMarker = NULL;
  CombatCurrentEnt_Y = 0.0f;
  if ((gCombatP) && (gCombatP->current_Ent)) {
    CombatBlock *block = COMBAT_BLOCK;
    playerData *actor = block->combatActors[gCombatP->current_Ent->index];
    if (actor) CombatCurrentEnt_Y = (actor->collision).pos.y;
  }
}

// Frees the marker scene.
void CombatSpellMarker::Free(void){
  if (gCombatSpellMarker) FREEQSCENE(gCombatSpellMarker);
}

// Drops the marker onto the ground under the aim point and draws it,
// `range` wide.
Gfx * CombatSpellMarker::Tick(Gfx *g,u8 delta,u8 range,u32 col){
  vec3f top;
  STACK_PAD(top);
  vec3f bottom;
  STACK_PAD(bottom);
  vec3f ground;
  STACK_PAD(ground);
  vec3f scale;
  STACK_PAD(scale);
  vec3f rotate;
  STACK_PAD(rotate);

  if (!gCombatSpellMarker) gCombatSpellMarker = load_borg_5_func(BORG5_SpellMarker);
  float size = range + 0.2f;
  Vec3Set(&top,(gCombatP->SpellMarkerPos).x,50.0f,(gCombatP->SpellMarkerPos).y);
  Vec3Set(&bottom,(gCombatP->SpellMarkerPos).x,-10.0f,(gCombatP->SpellMarkerPos).y);
  if (!CheckCollision(&(MAPCENTER.mapPointer)->dat,&top,&bottom,1.0f,&ground,NULL,0))
    Vec3Set(&ground,(gCombatP->SpellMarkerPos).x,CombatCurrentEnt_Y,(gCombatP->SpellMarkerPos).y);
  CLEAR(&scale);
  scale.y = 2.0f;
  scale.x = size;
  scale.z = size;
  CLEAR(&rotate);
  g = Render(g,gCombatSpellMarker,&rotate,&ground,&scale,0x40,col);
  CombatCurrentEnt_Y = ground.y;
  return g;
}
