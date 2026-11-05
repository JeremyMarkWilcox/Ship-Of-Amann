// =============================================================================
// Combat: spell and potion visual effects
//
// What the player sees when a spell is cast or a potion is drunk in battle:
// an animation on the caster, one on the target, and often a big scene that
// fades in and out over the target. While a spell is being cast the sky dims
// and the scenes wait. Actors can also be tinted or turned to stone
// (petrified) by some spells, and Light and Darkness change the world's light.
//
// Three pools of slots (each with a stack of free slot numbers):
//   - casts (64): one per cast; ties the caster, the target and up to three
//     effects together.
//   - effects (128): one per effect; a Borg7 animation (SpellVisEffectType
//     0-4) or a Borg5 scene (5 and 6). The scenes are shown one at a time.
//   - actors (16): one per actor taking part, with its tint/petrify state.
// Also the tables of which Borg file each spell's or potion's effect uses,
// and how much memory it needs (with too little free memory only the scenes
// are shown).
//
// Used by: the combat code (casting, potions), the combat loop (run and draw
// each frame), combat set-up and clean-up.
//
// The globals SpellVisuals, gSpellCastFade and gSceneLoadDelay belong to this
// file but stay in the data block for now.
//
// ROM: 0x8B890-0x8DDE0 (Rev 1); yaml name "combat/spellVisuals"
// =============================================================================
// BUILD: combat/spellVisuals 8b890
// Status: 33 of 34 functions match; 1 is parked (STUCK.md) and built from the
// ROM's bytes.

#include "globals.h"
#include "combat/Visuals.h"
#include "engine/particle.h"
#include "include_rom.h"

#define FILENAME "./src/combatspellvisuals.cpp"

// Allocates the three slot pools and fills their free-slot stacks.
void InitSpellVisuals(void){
  CLEAR(&SpellVisuals);
  ALLOCS(SpellVisuals.casts,sizeof(SpellVisualTypeA)*SpellVisCountA,217);
  N64memset(SpellVisuals.casts,0,sizeof(SpellVisualTypeA)*SpellVisCountA);
  ALLOCS(SpellVisuals.freeCasts,sizeof(s16)*SpellVisCountA,220);
  for (u32 i = 0; i < SpellVisCountA; i++) SpellVisuals.freeCasts[i] = i;
  ALLOCS(SpellVisuals.effects,sizeof(SpellVisualTypeB)*SpellVisCountB,230);
  N64memset(SpellVisuals.effects,0,sizeof(SpellVisualTypeB)*SpellVisCountB);
  ALLOCS(SpellVisuals.freeEffects,sizeof(s16)*SpellVisCountB,233);
  for (u32 i = 0; i < SpellVisCountB; i++) SpellVisuals.freeEffects[i] = i;
  ALLOCS(SpellVisuals.actors,sizeof(SpellVisualTypeC)*SpellVisCountC,243);
  N64memset(SpellVisuals.actors,0,sizeof(SpellVisualTypeC)*SpellVisCountC);
  ALLOCS(SpellVisuals.freeActors,sizeof(s16)*SpellVisCountC,246);
  for (u32 i = 0; i < SpellVisCountC; i++) SpellVisuals.freeActors[i] = i;
  gSpellVisualsActive = true;
}

// Dims the sky for a while (a spell is being cast).
void DimSkyForCast(void){
  SpellVisuals.skyDimmed = 1;
  SpellVisuals.skyDimTimer = 150;
  Sky::Set2Floats(0.5f,30.0f);
  SpellVisuals.castTimer = 300;
}

// Runs the sky dimming and the fade, and frees the casts whose effects are all
// finished.
void UpdateCasts(int delta){
  if (SpellVisuals.skyDimmed) {
    if (SpellVisuals.skyDimTimer < 1) {
      Sky::Set2Floats(1.0f,30.0f);
      SpellVisuals.skyDimmed = 0;
    }
    else SpellVisuals.skyDimTimer -= delta;
  }
  if (SpellVisuals.castTimer != 0) {
    // (the clamps are written as "x = cond ? limit : x" to match the original:
    // the ROM stores the value twice)
    gSpellCastFade += delta;
    gSpellCastFade = (gSpellCastFade > 30) ? 30 : gSpellCastFade;
    SpellVisuals.castTimer -= delta;
    SpellVisuals.castTimer = (SpellVisuals.castTimer < 0) ? 0 : SpellVisuals.castTimer;
  }
  else {
    gSpellCastFade -= delta;
    gSpellCastFade = (gSpellCastFade < 0) ? 0 : gSpellCastFade;
  }
  SpellVisuals.sceneAlpha = __cosf(((float)gSpellCastFade / 30.0f) * 1.5707965f); // 90 degrees in radians
  for (u32 i = 0; i < SpellVisCountA; i++) {
    SpellVisualTypeA *cast = &SpellVisuals.casts[i];
    if (cast->flags & SPELLVISUAL_ALLOCED) {
      bool doneA, doneB, doneC, lit;
      SpellVisualTypeB *effect;   // one pointer for all three checks
      s16 fx;
      fx = cast->casterEffect;
      if (fx != -1) {
        doneA = false;
        effect = &SpellVisuals.effects[fx];
        if (effect->flags & EFFECTVIS_DONE) {
          FreeEffect(fx);
          cast->casterEffect = -1;
          doneA = true;
        }
      }
      else doneA = true;
      fx = cast->targetEffect;
      if (fx != -1) {
        doneB = false;
        effect = &SpellVisuals.effects[fx];
        if (effect->flags & EFFECTVIS_DONE) {
          FreeEffect(fx);
          cast->targetEffect = -1;
          doneB = true;
        }
      }
      else doneB = true;
      fx = cast->sceneEffect;
      if (fx != -1) {
        doneC = false;
        effect = &SpellVisuals.effects[fx];
        if (effect->flags & EFFECTVIS_DONE) {
          FreeEffect(fx);
          cast->sceneEffect = -1;
          doneC = true;
        }
      }
      else doneC = true;
      if ((cast->SpellID == SpellInd_Darkness) || (cast->SpellID == SpellInd_Light)) {
        if (cast->flags & CASTVIS_LIGHT_ENDED) lit = true;
        else lit = false;
      }
      else lit = true;
      if (doneA && doneB && doneC && lit) {
        ReleaseActorSlot(cast->casterSlot);
        ReleaseActorSlot(cast->targetSlot);
        clear_SpellVisuals_ptr0_entry(i);
      }
    }
  }
}


// Frees cast slot `index`.
void clear_SpellVisuals_ptr0_entry(s16 index){
  SpellVisualTypeA *cast = &SpellVisuals.casts[index];
  if (cast->flags & SPELLVISUAL_ALLOCED) {
    CLEAR(cast);
    SpellVisuals.castCount--;
    SpellVisuals.freeCasts[SpellVisuals.castCount] = index;
  }
}

// Finds or makes the actor slot for `actor`; returns its number.
s16 GetActorSlot(playerData *actor){
  bool found = false;
  int i = 0;
  SpellVisualTypeC *entry;
  while (true) {
    entry = SpellVisuals.actors + i;   // (by index each pass, not a walking pointer)
    if ((entry->flags & SPELLVISUAL_ALLOCED) && (entry->playerDat == actor)) found = true;
    else i++;
    if (found || (SpellVisCountC <= i)) break;
  }
  if (found) {
    playerData *p = entry->playerDat;
    if (p->borg7P == NULL) Actor::ChangeAppearance(p,p->borg7);
    entry->useCount++;
  }
  else {
    if (actor->borg7P == NULL) Actor::ChangeAppearance(actor,actor->borg7);
    i = (u16)SpellVisuals.freeActors[SpellVisuals.actorCount];
    SpellVisuals.actorCount++;
    entry = SpellVisuals.actors + i;
    CLEAR(entry);
    entry->flags = SPELLVISUAL_ALLOCED;
    entry->playerDat = actor;
    entry->useCount = 1;
  }
  return (s16)i;
}


// Tints actor slot `index` for 150 frames and turns off its fog.
void TintActor(s16 index){
  SpellVisualTypeC *entry = SpellVisuals.actors + index;
  if (entry->flags & SPELLVISUAL_ALLOCED) {
    entry->timer = 150;
    FadeTintTo(entry->playerDat,30.0f,1.0f,1.0f,1.0f);
    Scene::UnsetFogFlag(entry->playerDat->borg7P->sceneDat);
    entry->flags |= ACTORVIS_TINTED;
  }
}

// Petrifies the actor of slot `index` (counted, so effects can overlap).
void spellvisuals_petrify(s16 index){
  SpellVisualTypeC *entry = SpellVisuals.actors + index;
  if (entry->flags & SPELLVISUAL_ALLOCED) {
    entry->petrifyCount++;
    entry->playerDat->petrified = true;
  }
}

// Ends one petrify on the actor of slot `index`.
void spellvisuals_petrify_2(s16 index){
  SpellVisualTypeC *entry = SpellVisuals.actors + index;
  if ((entry->flags & SPELLVISUAL_ALLOCED) && (entry->petrifyCount-- == 1)) {
    entry->playerDat->petrified = false;
  }
}

// Counts a Borg5 effect `fx` for actor slot `index`; starts the first one.
void QueueScene(s16 index,s16 fx){
  if (fx != -1) {
    SpellVisuals.scenesWaiting++;
    SpellVisuals.actors[index].scenesWaiting++;
    if (SpellVisuals.scenesWaiting == 1) ShowScene(fx);
  }
}

// Picks the next Borg5 effect to show after actor slot `index`'s one.
s16 NextScene(s16 index){
  SpellVisualTypeC *actor;   // one pointer for each pool, declared up front:
  SpellVisualTypeB *effect;  // written this way to match the original
  s16 slot = index + 1;
  slot %= SpellVisCountC;
  bool found = false;
  while (!found && (slot != index)) {
    actor = &SpellVisuals.actors[slot];
    if ((actor->flags & SPELLVISUAL_ALLOCED) && (actor->scenesWaiting != 0)) found = true;
    else {
      slot++;
      slot %= SpellVisCountC;
    }
  }
  actor = &SpellVisuals.actors[slot];
  s16 fx = actor->lastScene + 1;
  fx %= SpellVisCountB;
  found = false;
  while (!found && (fx != actor->lastScene)) {
    effect = &SpellVisuals.effects[fx];
    if ((effect->flags & SPELLVISUAL_ALLOCED) && ((s16)effect->ownerSlot == slot) && ((u32)(effect->type - SPELLVIS_SPELL_SCENE) < 2)) found = true;
    else {
      fx++;
      fx %= SpellVisCountB;
    }
  }
  actor->lastScene = fx;
  return fx;
}


// Counts down the tints and gives the actors their fog back when done.
void UpdateTints(int delta){
  for (u32 i = 0; i < SpellVisCountC; i++) {
    SpellVisualTypeC *entry = &SpellVisuals.actors[i];
    if ((entry->flags & SPELLVISUAL_ALLOCED) == 0) continue;
    if ((entry->flags & ACTORVIS_TINTED) == 0) continue;
    if (entry->timer <= 0) {
      FadeTintOut(entry->playerDat,30.0f);
      Borg7Header *b7 = entry->playerDat->borg7P;
      if (b7) Scene::SetFogFlag(b7->sceneDat);
      entry->flags &= ~ACTORVIS_TINTED;
    }
    else entry->timer -= delta;
  }
}

// Releases one use of actor slot `index`; frees it after the last.
void ReleaseActorSlot(s16 index){
  SpellVisualTypeC *entry = SpellVisuals.actors + index;
  if ((entry->flags & SPELLVISUAL_ALLOCED) && (--entry->useCount < 1)) {
    CLEAR(entry);
    SpellVisuals.actorCount--;
    SpellVisuals.freeActors[SpellVisuals.actorCount] = index;
  }
}

// Starts an effect of `type` (0-6) for spell or potion `id` on actor slot
// `actorSlot`. Returns the effect slot, or -1.
s16 StartEffect(s16 actorSlot,u32 id,u8 type){
  s16 slot = -1;
  s32 borg;
  u32 onGround;
  u32 memNeeded = 0;
  switch (type) {
  case SPELLVIS_CASTER:
    borg = getSpellB7_2(id,&memNeeded);
    onGround = ret0_80096300(id);
    goto check;
  case SPELLVIS_TARGET:
    borg = getSpellBorg7(id,&memNeeded);
    onGround = some_spellEnum_bool(id);
    goto check;
  case SPELLVIS_POTION:
    borg = GetPotionB7(id,&memNeeded);
    break;
  case SPELLVIS_SPECIAL_A:
    borg = 0x1caa;  // (Borg7 effect with no name yet)
    break;
  case SPELLVIS_SPECIAL_B:
    borg = 0x37f1;  // (Borg7 effect with no name yet)
    break;
  case SPELLVIS_SPELL_SCENE:
    borg = getSpellBorg5(id,&memNeeded);
    onGround = some_spellEnum_bool(id);
    memNeeded = 0;
    goto check;
  case SPELLVIS_POTION_SCENE:
    borg = getPotionB5(id,&memNeeded);
    onGround = 0;
    memNeeded = 0;
    goto check;
  default:
    borg = -1;
  }
  onGround = 0;
check:
  // not enough memory: only the Borg5 scenes can still be shown
  if ((int)get_memFree_2() < (int)memNeeded) {
    switch (type) {
    case SPELLVIS_SPELL_SCENE:
      borg = getSpellBorg5(id,&memNeeded);
      onGround = some_spellEnum_bool(id);
      break;
    case SPELLVIS_POTION_SCENE:
      borg = getPotionB5(id,&memNeeded);
      onGround = 0;
      break;
    default:
      borg = -1;
      onGround = 0;
    }
  }
  if (borg != -1) {
    slot = SpellVisuals.freeEffects[SpellVisuals.effectCount];
    SpellVisuals.effectCount++;
    SpellVisualTypeB *fx = SpellVisuals.effects + slot;
    fx->flags = 0;
    fx->ownerSlot = actorSlot;
    if ((type != SPELLVIS_SPELL_SCENE) && (type != SPELLVIS_POTION_SCENE)) { // a Borg7 effect: load it now
      Borg7Header *b7 = loadBorg7(borg,&gGlobals.gameVars.particleHead);
      SceneData *scene = b7->sceneDat;
      Scene::SetFlag40(scene);
      Scene::SetFlag4(scene);
      fx->b7 = b7;
      fx->flags |= EFFECTVIS_START_ANI;
    }
    else fx->b7 = NULL; // a Borg5 scene: loaded when its turn comes
    fx->borgIndex = borg;
    SpellVisualTypeC *owner = SpellVisuals.actors + (s16)fx->ownerSlot;
    fx->memNeeded = memNeeded;
    Vec3Copy(&(owner->playerDat->collision).pos,&fx->pos);
    (fx->pos).y -= (owner->playerDat->collision).radius;
    if (onGround) fx->height = gEntityDB->GetHeight(owner->playerDat->ent_ID);
    else fx->height = 0.0f;
    (fx->pos).y += fx->height;
    Borg7Header *b7 = owner->playerDat->borg7P;
    if (b7) Scene::SceneGetLocatorPos(b7->sceneDat,&fx->loc3Pos,3);
    fx->type = type;
    fx->flags |= SPELLVISUAL_ALLOCED;
  }
  return slot;
}

// Links effect `fx` to the scenes of actor slots `from` and `to`.
void LinkEffectScenes(s16 fx,s16 from,s16 to){
  if (fx == -1) return;
  SpellVisualTypeB *effect = &SpellVisuals.effects[fx];
  if (effect->flags & SPELLVISUAL_ALLOCED) {
    SceneData *scene = effect->b7->sceneDat;
    SceneData *sceneFrom;
    SceneData *sceneTo;
    if (from != -1) {
      SpellVisualTypeC *actor = &SpellVisuals.actors[from];
      Borg7Header *b7 = actor->playerDat->borg7P;
      if (b7 != NULL) sceneFrom = b7->sceneDat;
      else sceneFrom = NULL;
    }
    else sceneFrom = NULL;
    if (to != -1) {
      SpellVisualTypeC *actor = &SpellVisuals.actors[to];
      Borg7Header *b7 = actor->playerDat->borg7P;
      if (b7 != NULL) sceneTo = b7->sceneDat;
      else sceneTo = NULL;
    }
    else sceneTo = NULL;
    scene->particleHead = &gGlobals.gameVars.particleHead;
    scene->locatorScene1 = sceneFrom;
    scene->locatorScene2 = sceneTo;
  }
}

// Stops the particle emitters of a Borg7 effect.
void StopEffectEmitters(s16 index){
  SpellVisualTypeB *fx = SpellVisuals.effects + index;
  if ((fx->flags & SPELLVISUAL_ALLOCED) && (fx->type != SPELLVIS_SPELL_SCENE) && (fx->type != SPELLVIS_POTION_SCENE)) {
    Particle::UnsetSceneEmmiter(&gGlobals.gameVars.particleHead,fx->b7->sceneDat);
  }
}

// Starts showing Borg5 effect `index` (loaded and faded in by
// processSpellVisuals).
void ShowScene(s16 index){
  SpellVisualTypeB *fx = &SpellVisuals.effects[index];
  if (fx->flags & SPELLVISUAL_ALLOCED) {
    fx->flags |= EFFECTVIS_TO_LOAD;
    SpellVisuals.sceneLifespan = 125;
    SpellVisuals.sceneTime = 0;
  }
}

// Moves, animates and fades all effects by `delta` frames.
void processSpellVisuals(u32 delta){
  // (the effect, its actor and the scene are declared up front: written this way
  // to match the original)
  SpellVisualTypeB *fx;
  SpellVisualTypeC *owner;
  SceneData *scene;
  for (u32 i = 0; i < SpellVisCountB; i++) {
    fx = &SpellVisuals.effects[i];
    if ((fx->flags & SPELLVISUAL_ALLOCED) == 0) continue;
    owner = SpellVisuals.actors + (s16)fx->ownerSlot;
    if (!(owner->flags & SPELLVISUAL_ALLOCED))
      CRASH("ProcessSpellVisuals","!(pPlayer->flags & SPELLVISUAL_ALLOCED)");
    if ((owner->flags & ACTORVIS_LEFT) == 0) { // follow the actor
      Vec3Copy(&(owner->playerDat->collision).pos,&fx->pos);
      (fx->pos).y = ((fx->pos).y - (owner->playerDat->collision).radius) + fx->height;
      Borg7Header *b7 = owner->playerDat->borg7P;
      if (b7) Scene::SceneGetLocatorPos(b7->sceneDat,&fx->loc3Pos,3);
    }
    switch (fx->type) {
    case SPELLVIS_CASTER: case SPELLVIS_TARGET: case SPELLVIS_POTION: case SPELLVIS_SPECIAL_A: case SPELLVIS_SPECIAL_B: { // Borg7 effects: play the animation
      Borg7Header *b7 = fx->b7;
      scene = b7->sceneDat;
      if (fx->flags & EFFECTVIS_START_ANI) {
        Borg7_SetAnimation(b7,5);
        fx->flags &= ~EFFECTVIS_START_ANI;
      }
      for (u32 n = 0; n < delta; n++) {
        if (scene->aniTime < b7->current->b6->dat->aniLength) Borg7_TickOnce(b7);
      }
      if (scene->aniTime < b7->current->b6->dat->aniLength) {
        Scene::MatrixASetPos(scene,(fx->pos).x,(fx->pos).y,(fx->pos).z);
        Scene::SetModelTint(scene,gGlobals.brightness * 255,gGlobals.brightness * 255,gGlobals.brightness * 255,0xff);
      }
      else if (!Particle::SceneHasEmmiter(scene->particleHead,scene)) fx->flags |= EFFECTVIS_DONE;
      break;
    }
    case SPELLVIS_SPELL_SCENE: case SPELLVIS_POTION_SCENE: // Borg5 scenes: load, fade in and out, then hand over
      if (fx->flags & EFFECTVIS_TO_LOAD) {
        if (!gSceneLoadDelay) {
          if ((int)fx->memNeeded < (int)get_memFree_2()) {
            scene = BorgAnimLoadScene(fx->borgIndex);
            Scene::SetFlag40(scene);
            Scene::SetFlag4(scene);
            fx->SceneDat = scene;
            fx->flags = (fx->flags & ~EFFECTVIS_TO_LOAD) | EFFECTVIS_SHOWING;
          }
          else {
            fx->b7 = NULL;
            fx->flags = (fx->flags & ~EFFECTVIS_TO_LOAD) | EFFECTVIS_SHOWING;
          }
          gSceneLoadDelay = 5;
        }
        else gSceneLoadDelay--;
      }
      if (fx->flags & EFFECTVIS_SHOWING) {
        scene = fx->SceneDat;
        if (SpellVisuals.castTimer == 0) SpellVisuals.sceneTime += delta;
        if ((int)SpellVisuals.sceneTime >= SpellVisuals.sceneLifespan) fx->flags = (fx->flags & ~EFFECTVIS_SHOWING) | EFFECTVIS_SHOWN;
        else if (scene) {
          float fade = __sinf(((float)(int)SpellVisuals.sceneTime / (float)SpellVisuals.sceneLifespan) * 3.14f) * 255; // 3.14: half a turn
          Scene::MatrixASetPos(scene,(fx->loc3Pos).x,(fx->loc3Pos).y,(fx->loc3Pos).z);
          Scene::SetModelTint(scene,gGlobals.brightness * 255,gGlobals.brightness * 255,gGlobals.brightness * 255,fade * SpellVisuals.sceneAlpha);
        }
      }
      if (fx->flags & EFFECTVIS_SHOWN) {
        if (fx->SceneDat) FREEQSCENE(fx->SceneDat);
        fx->b7 = NULL;
        fx->flags &= ~EFFECTVIS_SHOWN;
        ShowScene(NextScene((s16)fx->ownerSlot));
      }
      if (fx->flags & EFFECTVIS_CAST_ENDED) { // ended and faded out: done
        if (!(fx->flags & EFFECTVIS_SHOWING)) fx->flags = (fx->flags & ~EFFECTVIS_CAST_ENDED) | EFFECTVIS_DONE;
      }
      break;
    }
  }
}



// Draws all effects.
Gfx * RenderSpellEffects(Gfx *g,int delta){
  for (u32 i = 0; i < SpellVisCountB; i++) {
    SpellVisualTypeB *fx = &SpellVisuals.effects[i];
    if (fx->flags & SPELLVISUAL_ALLOCED) {
      switch (fx->type) {
      case SPELLVIS_CASTER: case SPELLVIS_TARGET: case SPELLVIS_POTION: case SPELLVIS_SPECIAL_A: case SPELLVIS_SPECIAL_B: // Borg7 effects
        g = Borg7_Render(g,fx->b7);
        break;
      case SPELLVIS_SPELL_SCENE: case SPELLVIS_POTION_SCENE: // Borg5 scenes, once loaded
        if ((fx->flags & EFFECTVIS_SHOWING) && (fx->SceneDat)) g = BorgAnimDrawScene(g,fx->SceneDat);
        break;
      }
    }
  }
  return g;
}

// Frees effect slot `index`.
void FreeEffect(s16 index){
  SpellVisualTypeB *fx = SpellVisuals.effects + index;
  if (fx->flags & SPELLVISUAL_ALLOCED) {
    switch (fx->type) {
    case SPELLVIS_CASTER: case SPELLVIS_TARGET: case SPELLVIS_POTION: case SPELLVIS_SPECIAL_A: case SPELLVIS_SPECIAL_B:
      StopEffectEmitters(index);
      FREEQB7(fx->b7);
      break;
    case SPELLVIS_SPELL_SCENE: case SPELLVIS_POTION_SCENE: {
      SpellVisuals.scenesWaiting--;
      Borg7Header *b7 = fx->b7;
      SpellVisuals.actors[(s16)fx->ownerSlot].scenesWaiting--;
      if (b7) {
        FREEQSCENE(fx->SceneDat);
        fx->b7 = NULL;
      }
      break;
    }
    }
    CLEAR(fx);
    SpellVisuals.effectCount--;
    SpellVisuals.freeEffects[SpellVisuals.effectCount] = index;
  }
}

// Starts the visuals of `spell` cast by `caster` on `target`. `mode` -2 and
// -1 are the special one-effect cases. Returns the cast slot.
u16 StartSpellVisuals(playerData *caster,playerData *target,u32 spell,s32 mode){
  u16 index = SpellVisuals.freeCasts[SpellVisuals.castCount];
  SpellVisuals.castCount++;
  SpellVisualTypeA *cast = SpellVisuals.casts + index;
  cast->flags = 0;
  cast->SpellID = spell;
  cast->casterSlot = GetActorSlot(caster);
  cast->targetSlot = GetActorSlot(target);
  if (mode == -2) {
    cast->casterEffect = StartEffect(cast->casterSlot,spell,SPELLVIS_SPECIAL_A);
    cast->targetEffect = -1;
    cast->sceneEffect = -1;
    LinkEffectScenes(cast->casterEffect,cast->casterSlot,cast->targetSlot);
  }
  else if (mode == -1) {
    cast->casterEffect = -1;
    cast->targetEffect = StartEffect(cast->targetSlot,spell,SPELLVIS_SPECIAL_B);
    cast->sceneEffect = -1;
    LinkEffectScenes(cast->targetEffect,cast->targetSlot,cast->casterSlot);
  }
  else {
    cast->casterEffect = StartEffect(cast->casterSlot,spell,SPELLVIS_CASTER);
    cast->targetEffect = StartEffect(cast->targetSlot,spell,SPELLVIS_TARGET);
    cast->sceneEffect = StartEffect(cast->targetSlot,spell,SPELLVIS_SPELL_SCENE);
    LinkEffectScenes(cast->casterEffect,cast->casterSlot,cast->targetSlot);
    LinkEffectScenes(cast->targetEffect,cast->targetSlot,cast->casterSlot);
    QueueScene(cast->targetSlot,cast->sceneEffect);
    DimSkyForCast();
    TintActor(cast->casterSlot);
    TintActor(cast->targetSlot);
    switch (cast->SpellID) {
    case SpellInd_WallOfBones:
    case SpellInd_FrozenDoom:
    case SpellInd_WebOfStarlight:
      spellvisuals_petrify(cast->targetSlot);
      break;
    case SpellInd_Darkness:
      World::spellvisuals_1(TerrainPointer,1.0f,60.0f,0);
      break;
    case SpellInd_Light:
      World::spellvisuals_1(TerrainPointer,0.5f,60.0f,0);
      break;
    }
  }
  cast->flags |= SPELLVISUAL_ALLOCED;
  return index;
}

// Starts the visuals of `potion` drunk by `actor`. Returns the cast slot.
u16 SpellVisuals_InitEffect(playerData *actor,u32 potion){
  u16 index = SpellVisuals.freeCasts[SpellVisuals.castCount];
  SpellVisuals.castCount++;
  SpellVisualTypeA *cast = SpellVisuals.casts + index;
  cast->flags = 0;
  cast->SpellID = potion;
  cast->casterSlot = GetActorSlot(actor);
  cast->targetSlot = GetActorSlot(actor);
  cast->casterEffect = -1;
  cast->targetEffect = StartEffect(cast->targetSlot,potion,SPELLVIS_POTION);
  cast->sceneEffect = StartEffect(cast->targetSlot,potion,SPELLVIS_POTION_SCENE);
  LinkEffectScenes(cast->targetEffect,cast->targetSlot,cast->casterSlot);
  QueueScene(cast->targetSlot,cast->sceneEffect);
  cast->flags |= SPELLVISUAL_ALLOCED;
  return index;
}

// Runs and draws all spell visuals for one frame.
Gfx * SpellVisualsFrame(Gfx *g,int delta){
  processSpellVisuals(delta);
  UpdateTints(delta);
  UpdateCasts(delta);
  return RenderSpellEffects(g,delta);
}

// Ends cast `index`: undoes its lasting effects and lets its last effect end.
void EndCastVisuals(int index){
  SpellVisualTypeA *cast = SpellVisuals.casts + index;
  if ((cast->flags & SPELLVISUAL_ALLOCED) == 0) return;
  switch (cast->SpellID) {
  case SpellInd_WallOfBones:
  case SpellInd_FrozenDoom:
  case SpellInd_WebOfStarlight:
    spellvisuals_petrify_2(cast->targetSlot);
    break;
  case SpellInd_Darkness:
  case SpellInd_Light:
    cast->flags |= CASTVIS_LIGHT_ENDED;
    World::spellvisuals_2(TerrainPointer,60.0f);
    break;
  }
  s16 index2 = cast->sceneEffect;
  if (index2 != -1) {
    SpellVisualTypeB *fx = &SpellVisuals.effects[index2];
    if (fx->flags & SPELLVISUAL_ALLOCED) fx->flags |= EFFECTVIS_CAST_ENDED;
  }
}

// Marks `actor`'s slot so its effects stop following it.
void StopFollowingActor(playerData *actor){
  bool found = false;
  u32 i = 0;
  SpellVisualTypeC *entry;
  SpellVisualTypeC *next = SpellVisuals.actors;
  do {
    entry = next;
    if ((entry->flags & SPELLVISUAL_ALLOCED) && (entry->playerDat == actor)) found = true;
    else {
      next = entry + 1;
      i++;
    }
    if (found) break;
  } while (i < SpellVisCountC);
  if (found) entry->flags |= ACTORVIS_LEFT;
}


// Frees every effect and the three pools, undoing tints and petrify.
void combatspellvisuals_free(void){
  u32 i;
  for (i = 0; i < SpellVisCountB; i++) {
    SpellVisualTypeB *fx = &SpellVisuals.effects[i];
    if ((fx->flags & SPELLVISUAL_ALLOCED) && (fx->b7 != NULL)) {
      switch (fx->type) {
      case SPELLVIS_CASTER: case SPELLVIS_TARGET: case SPELLVIS_POTION: case SPELLVIS_SPECIAL_A: case SPELLVIS_SPECIAL_B:
        StopEffectEmitters(i);
        FREEQB7(fx->b7);
        break;
      case SPELLVIS_SPELL_SCENE: case SPELLVIS_POTION_SCENE:
        FREEQSCENE(fx->SceneDat);
        break;
      }
    }
  }
  HFREE(SpellVisuals.effects,1846);
  HFREE(SpellVisuals.freeEffects,1847);
  for (i = 0; i < SpellVisCountC; i++) {
    SpellVisualTypeC *entry = &SpellVisuals.actors[i];
    if ((entry->flags & SPELLVISUAL_ALLOCED) == 0) continue;
    if (entry->flags & ACTORVIS_LEFT) continue;
    FadeTintOut(entry->playerDat,30.0f);
    Borg7Header *b7 = entry->playerDat->borg7P;
    if (b7) Scene::SetFogFlag(b7->sceneDat);
    entry->playerDat->petrified = false;
  }
  // PORT (the battle tour, BT-03): the actors' list is freed after the casts below, which end their holds through it
  // (spellvisuals_petrify_2 reads and writes SpellVisuals.actors). The ROM freed it first: a battle that ended with a
  // hold spell still on someone wrote into freed memory, on PC into the heap's own block links (a crash at the next
  // free).
  for (i = 0; i < SpellVisCountA; i++) {
    SpellVisualTypeA *cast = &SpellVisuals.casts[i];
    if (cast->flags & SPELLVISUAL_ALLOCED) {
      switch (cast->SpellID) {
      case SpellInd_WallOfBones:
      case SpellInd_FrozenDoom:
      case SpellInd_WebOfStarlight:
        spellvisuals_petrify_2(cast->targetSlot);
        break;
      case SpellInd_Darkness:
      case SpellInd_Light:
        World::spellvisuals_2(TerrainPointer,1.0f);
        break;
      }
    }
  }
  HFREE(SpellVisuals.actors,1871);
  HFREE(SpellVisuals.freeActors,1872);
  HFREE(SpellVisuals.casts,1904);
  HFREE(SpellVisuals.freeCasts,1905);
  CLEAR(&SpellVisuals);
}

// No caster effect sits at the caster's height.
u32 ret0_80096300(u32 spell){return 0;}

// The caster's Borg7 effect for a spell, and the memory it needs.
s32 getSpellB7_2(u32 spell,u32 *memNeeded){
  s32 borg;
  u32 mem = 0;
  switch (spell) {
  case SpellInd_AirShield: borg = 0x1ad9; mem = 0x4c00; break;
  case SpellInd_AuraOfDeath: borg = 0x1af8; mem = 0xc400; break;
  case SpellInd_SolarWrath: borg = 0x1b29; mem = 0x22800; break;
  case SpellInd_Banishing: borg = 0x1b37; mem = 0x4c00; break;
  case SpellInd_Brilliance: borg = 0x1b51; mem = 0x11c00; break;
  case SpellInd_CheatDeath: borg = 0x1b68; mem = 0x4000; break;
  case SpellInd_Darkness: borg = 0x1bd8; mem = 0x17400; break;
  case SpellInd_Dexterity: borg = BORG7_PotionFXDexterity; mem = 0x11c00; break;
  case SpellInd_Endurance: borg = 0x1c8e; mem = 0x11c00; break;
  case SpellInd_Haste: borg = 0x1cf3; mem = 0x5800; break;
  case SpellInd_Light: borg = 0x1d31; mem = 0xc400; break;
  case SpellInd_Mirror: borg = 0x1d43; mem = 0xc800; break;
  case SpellInd_RemovePoison: borg = 0x1d7a; mem = 0x11c00; break;
  case SpellInd_Opening: borg = 0x1da1; mem = 0x8c00; break;
  case SpellInd_Photosynthesis: borg = 0x1db6; mem = 0x4800; break;
  case SpellInd_SenseAura: borg = 0x1dbd; mem = 0x3400; break;
  case SpellInd_StarlightShield: borg = 0x1e0e; mem = 0x4800; break;
  case SpellInd_SpiritShield: borg = 0x1de7; mem = 0x5800; break;
  case SpellInd_Stamina: borg = 0x1dfd; mem = 0x7c00; break;
  case SpellInd_Strength: borg = BORG7_PotionFXStrength; mem = 0x11c00; break;
  case SpellInd_VsElemental: borg = 0x1e65; mem = 0x9000; break;
  case SpellInd_VsNaming: borg = 0x1e76; mem = 0x6800; break;
  case SpellInd_VsNecromancy: borg = 0x1e89; mem = 0x6800; break;
  case SpellInd_VsStar: borg = 0x1e9d; mem = 0x3400; break;
  case SpellInd_Teleportation: borg = 0x1e50; mem = 0x3800; break;
  case SpellInd_WraithTouch: borg = 0x1ef7; mem = 0x1800; break;
  // no effect for these:
  case SpellInd_Immolation: case SpellInd_Escape: case SpellInd_ControlElem:
  case SpellInd_debilitation: case SpellInd_DragonFlames:
  case SpellInd_EarthSmite: case SpellInd_Fireball: case SpellInd_Lightning:
  case SpellInd_Wind: case SpellInd_Stupidity: case SpellInd_Charming:
  case SpellInd_ControlMarquis: case SpellInd_detectingTraps:
  case SpellInd_Weakness: case SpellInd_AcidBolt: case SpellInd_ControlZombies:
  case SpellInd_CrushingDeath: case SpellInd_Exhaustion:
  case SpellInd_tapStamina: case SpellInd_WallOfBones: case SpellInd_Poison:
  case SpellInd_DispelElemental: case SpellInd_DispelNaming:
  case SpellInd_DispelNecro: case SpellInd_DispelStar:
  case SpellInd_DetectMoonPhase: case SpellInd_DetectSunPhase:
  case SpellInd_Clumsiness: case SpellInd_FrozenDoom: case SpellInd_Stealth:
  case SpellInd_StellarGravity: case SpellInd_WebOfStarlight:
  case SpellInd_Whitefire:
  default: borg = -1;
  }
  *memNeeded = mem;
  return borg;
}

// True for the spells whose target effect sits at the target's height.
bool some_spellEnum_bool(u32 spell){
  switch (spell) {
  case SpellInd_ControlElem:
  case SpellInd_debilitation:
  case SpellInd_Stupidity:
  case SpellInd_Charming:
  case SpellInd_ControlMarquis:
  case SpellInd_Weakness:
  case SpellInd_ControlZombies:
  case SpellInd_CrushingDeath:
  case SpellInd_Exhaustion:
  case SpellInd_Clumsiness:
    return true;
  }
  return false;
}

// The target's Borg7 effect for a spell, and the memory it needs.
s32 getSpellBorg7(u32 spell,u32 *memNeeded){
  s32 borg;
  u32 mem = 0;
  switch (spell) {
  case SpellInd_AcidBolt: borg = 0x1ac6; mem = 0x5000; break;
  case SpellInd_Charming: borg = 0x1b79; mem = 0x4000; break;
  case SpellInd_ControlElem: borg = 0x1b87; mem = 0x5000; break;
  case SpellInd_ControlMarquis: borg = 0x1b95; mem = 0x5000; break;
  case SpellInd_ControlZombies: borg = 0x1ba3; mem = 0x5000; break;
  case SpellInd_CrushingDeath: borg = 0x1bbc; mem = 0xc400; break;
  case SpellInd_debilitation: borg = 0x1bf3; mem = 0x2c00; break;
  case SpellInd_DispelElemental: borg = 0x1c07; mem = 0x1fc00; break;
  case SpellInd_DispelNaming: borg = 0x1c18; mem = 0x6000; break;
  case SpellInd_DispelNecro: borg = 0x1c30; mem = 0x1cc00; break;
  case SpellInd_DispelStar: borg = 0x1c44; mem = 0xf800; break;
  case SpellInd_DragonFlames: borg = 0x1c55; mem = 0x4c00; break;
  case SpellInd_EarthSmite: borg = 0x1c66; mem = 0x8000; break;
  case SpellInd_Escape: case SpellInd_Banishing: borg = 0x1c9f; mem = 0x4800; break;
  case SpellInd_Clumsiness: borg = 0x1cb9; mem = 0x2400; break;
  case SpellInd_Fireball: borg = 0x1cc9; mem = 0x5000; break;
  case SpellInd_FrozenDoom: borg = 0x1cdb; mem = 0x7800; break;
  case SpellInd_Immolation: borg = 0x1d0d; mem = 0x6000; break;
  case SpellInd_Lightning: borg = 0x1d21; mem = 0x8000; break;
  case SpellInd_Stupidity: borg = 0x1d52; mem = 0x2800; break;
  case SpellInd_SenseAura: borg = 0x1dc4; mem = 0x1c00; break;
  case SpellInd_Exhaustion: borg = 0x1dd6; mem = 0x5000; break;
  case SpellInd_StellarGravity: borg = 0x1e32; mem = 0x7800; break;
  case SpellInd_tapStamina: borg = 0x1e42; mem = 0x5400; break;
  case SpellInd_WallOfBones: borg = 0x1ec0; mem = 0xc800; break;
  case SpellInd_Weakness: borg = 0x1ecd; mem = 0x2800; break;
  case SpellInd_WebOfStarlight: borg = 0x1e1c; mem = 0x3800; break;
  case SpellInd_Whitefire: borg = 0x1edf; mem = 0x8400; break;
  case SpellInd_Wind: borg = 0x1eec; mem = 0xa400; break;
  // no effect for these:
  case SpellInd_RemovePoison: case SpellInd_AirShield: case SpellInd_Strength:
  case SpellInd_Teleportation: case SpellInd_Brilliance:
  case SpellInd_detectingTraps: case SpellInd_Endurance: case SpellInd_Opening:
  case SpellInd_CheatDeath: case SpellInd_AuraOfDeath:
  case SpellInd_WraithTouch: case SpellInd_Darkness: case SpellInd_Haste:
  case SpellInd_Stamina: case SpellInd_SpiritShield: case SpellInd_Poison:
  case SpellInd_Mirror: case SpellInd_VsElemental: case SpellInd_VsNaming:
  case SpellInd_VsNecromancy: case SpellInd_VsStar:
  case SpellInd_Photosynthesis: case SpellInd_SolarWrath:
  case SpellInd_StarlightShield: case SpellInd_DetectMoonPhase:
  case SpellInd_DetectSunPhase: case SpellInd_Dexterity: case SpellInd_Light:
  case SpellInd_Stealth:
  default: borg = -1;
  }
  *memNeeded = mem;
  return borg;
}

// The target's Borg5 (fading scene) effect for a spell, and its memory.
s32 getSpellBorg5(u32 spell,u32 *memNeeded){
  s32 borg;
  u32 mem = 0;
  switch (spell) {
  case SpellInd_AcidBolt: borg = 0x1ac7; mem = 0x2000; break;
  case SpellInd_Charming: borg = 0x1b6b; mem = 0x2400; break;
  case SpellInd_ControlElem: borg = 0x1ba4; mem = 0x2400; break;
  case SpellInd_ControlMarquis: borg = 0x1ba5; mem = 0x2400; break;
  case SpellInd_ControlZombies: borg = 0x1ba6; mem = 0x2400; break;
  case SpellInd_debilitation: borg = 0x1be7; mem = 0x2800; break;
  case SpellInd_Clumsiness: borg = 0x1cad; mem = 0x2800; break;
  case SpellInd_FrozenDoom: borg = 0x1ccf; mem = 0x3400; break;
  case SpellInd_Immolation: borg = 0x1d0f; mem = 0x2000; break;
  case SpellInd_Stupidity: borg = 0x1d46; mem = 0x2800; break;
  case SpellInd_Exhaustion: borg = 0x1dc7; mem = 0x3800; break;
  case SpellInd_StellarGravity: borg = 0x1e21; mem = 0x2800; break;
  case SpellInd_WallOfBones: borg = 0x1ea9; mem = 0x6400; break;
  case SpellInd_Weakness: borg = 0x1ec3; mem = 0x2800; break;
  case SpellInd_AirShield: borg = 0x1acc; mem = 0x2000; break;
  case SpellInd_AuraOfDeath: borg = 0x1add; mem = 0x2c00; break;
  case SpellInd_SolarWrath: borg = 0x1b07; mem = 0x5c00; break;
  case SpellInd_Brilliance: borg = 0x1b47; mem = 0x3c00; break;
  case SpellInd_CheatDeath: borg = 0x1b56; mem = 0x2400; break;
  case SpellInd_Dexterity: borg = 0x1bf4; mem = 0x3c00; break;
  case SpellInd_Endurance: borg = 0x1c76; mem = 0x3c00; break;
  case SpellInd_Haste: borg = 0x1ce3; mem = 0x3000; break;
  case SpellInd_Mirror: borg = 0x1d34; mem = 0x2000; break;
  case SpellInd_Photosynthesis: borg = 0x1da6; mem = 0x2000; break;
  case SpellInd_StarlightShield: case SpellInd_WebOfStarlight: borg = 0x1e02; mem = 0x2000; break;
  case SpellInd_SpiritShield: borg = 0x1ddb; mem = 0x2000; break;
  case SpellInd_Stamina: borg = 0x1dec; mem = 0x2400; break;
  case SpellInd_Strength: borg = 0x1e33; mem = 0x3c00; break;
  case SpellInd_VsElemental: borg = 0x1e55; mem = 0x3400; break;
  case SpellInd_VsNaming: borg = 0x1e69; mem = 0x3c00; break;
  case SpellInd_VsNecromancy: borg = 0x1e7a; mem = 0x3c00; break;
  case SpellInd_VsStar: borg = 0x1e8d; mem = 0x2400; break;
  case SpellInd_WraithTouch: borg = 0x1efc; mem = 0x2800; break;
  // no effect for these:
  case SpellInd_Escape: case SpellInd_RemovePoison: case SpellInd_DragonFlames:
  case SpellInd_EarthSmite: case SpellInd_Fireball: case SpellInd_Lightning:
  case SpellInd_Wind: case SpellInd_Teleportation: case SpellInd_Banishing:
  case SpellInd_detectingTraps: case SpellInd_Opening: case SpellInd_SenseAura:
  case SpellInd_CrushingDeath: case SpellInd_Darkness:
  case SpellInd_tapStamina: case SpellInd_Poison:
  case SpellInd_DispelElemental: case SpellInd_DispelNaming:
  case SpellInd_DispelNecro: case SpellInd_DispelStar:
  case SpellInd_DetectMoonPhase: case SpellInd_DetectSunPhase:
  case SpellInd_Light: case SpellInd_Stealth: case SpellInd_Whitefire:
  default: borg = -1;
  }
  *memNeeded = mem;
  return borg;
}

// The Borg7 effect for a potion, and the memory it needs.
s32 GetPotionB7(u32 potion,u32 *memNeeded){
  s32 borg;
  u32 mem = 0;
  switch (potion) {
  case POTION_ACID: borg = BORG7_PotionFXAcid; mem = 0x3c00; break;
  case POTION_DEXTERITY: borg = BORG7_PotionFXDexterity; mem = 0x12000; break;
  case POTION_STRENGTH: borg = BORG7_PotionFXStrength; mem = 0x12000; break;
  case POTION_STAMINA: borg = BORG7_PotionFXStamina; mem = 0x4800; break;
  case POTION_SLEEP: borg = BORG7_PotionFXSleep; mem = 0x3c00; break;
  case POTION_FIRE: borg = BORG7_PotionFXFire; mem = 0x3000; break;
  case POTION_INFERNO: borg = BORG7_PotionFXInferno; mem = 0x6400; break;
  case POTION_HEALING: borg = BORG7_PotionFXHealing; mem = 0x4000; break;
  case POTION_CURING: borg = BORG7_PotionFXCuring; mem = 0x6400; break;
  case POTION_RESTORE: borg = BORG7_PotionFXRestore; mem = 0x5000; break;
  case POTION_ANTIDOTE: borg = BORG7_PotionFXAntidote; mem = 0x4400; break;
  case POTION_DEFENCE: borg = BORG7_PotionFXDefence; mem = 0x5400; break;
  // no effect for these:
  case POTION_ASPECT: case POTION_JUMPING: case POTION_CLARITY:
  case POTION_CHARISMA: case POTION_STEALTH:
  default: borg = -1;
  }
  *memNeeded = mem;
  return borg;
}

// The Borg5 (fading scene) effect for a potion, and its memory.
s32 getPotionB5(u32 potion,u32 *memNeeded){
  s32 borg;
  u32 mem = 0;
  switch (potion) {
  case POTION_ACID: borg = 0x19c0; mem = 0x2000; break;
  case POTION_STRENGTH: borg = 0x1aa1; mem = 0x3c00; break;
  case POTION_DEXTERITY: borg = 0x1a30; mem = 0x3c00; break;
  case POTION_DEFENCE: borg = 0x1a14; mem = 0x2000; break;
  case POTION_FIRE: case POTION_INFERNO: case POTION_SLEEP: case POTION_HEALING:
  case POTION_STAMINA: case POTION_CURING: case POTION_ANTIDOTE: case POTION_RESTORE:
  case POTION_ASPECT: case POTION_JUMPING: case POTION_CLARITY: case POTION_CHARISMA:
  case POTION_STEALTH:
  default: borg = -1; // no scene for these

  }
  *memNeeded = mem;
  return borg;
}

// True for the flying monsters (unused).
bool IsFlyingMonster(int entity){
  int flyers[] = {
    EntInd_Darkenbat,EntInd_GiantBat,EntInd_Wyvern,EntInd_Gryphon,
    EntInd_Harpy,EntInd_DryadMale,EntInd_DryadFemale,0};
  STACK_PAD(flyers);
  int *p = flyers;
  int e;
  while ((e = *p++) != 0) {
    if (e == entity) return true;
  }
  return false;
}

// Stops the particle emitters of every Borg7 effect, if the spell visuals are
// set up. (Empty in the debug build, hence the name.)
void noop_800969a4(){
  if (gSpellVisualsActive && SpellVisuals.effects) {
    for (u32 i = 0; i < SpellVisCountB; i++) {
      SpellVisualTypeB *fx = &SpellVisuals.effects[i];
      if ((fx->flags & SPELLVISUAL_ALLOCED) && (fx->b7)) {
        switch (fx->type) {
        case SPELLVIS_CASTER: case SPELLVIS_TARGET: case SPELLVIS_POTION: case SPELLVIS_SPECIAL_A: case SPELLVIS_SPECIAL_B: // the Borg7 effects
          StopEffectEmitters(i);
        }
      }
    }
  }
}
