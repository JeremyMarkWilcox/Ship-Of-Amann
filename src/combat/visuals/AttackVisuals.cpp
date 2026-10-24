// =============================================================================
// Combat: attack effects
//
// Up to 8 animated effects (Borg7 scenes) that play on a combat actor when it
// is hit, following the actor. Each runs its animation once and is freed
// when its particles are gone. (Nothing in the game calls Add, so in practice
// the list stays empty.)
//
// Used by: the combat loop (Init / Render each frame / Free), actor removal
// (FreePlayer).
//
// The global attackVisualVars belongs to this file but stays in the data
// block for now.
//
// ROM: 0x8A600-0x8AB30 (Rev 1); yaml name "combat/attackVisuals"
// BUILD: combat/attackVisuals 8a600   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "combat/Visuals.h"

#define FILENAME "./src/combatattackvisuals.cpp"
#define ATTACKVISUAL_MAXVISUALS 8

// the effect slots, and a stack of free slot numbers
struct CombatAttackVisuals_struct {
  AttackVisualStruct3 *p;
  u8 *bytearray;
  u8 iFreeVisual;
};

CombatAttackVisuals_struct attackVisualVars;  // PORT: was extern (N64 data block). TODO(A3): initial values from ROM 0xE3DF0

// Allocates the 8 effect slots and the stack of free slot numbers.
void CombatAttackVisuals::Init(void){
  CLEAR(&attackVisualVars);
  ALLOCS(attackVisualVars.p,sizeof(AttackVisualStruct3)*ATTACKVISUAL_MAXVISUALS,103);
  N64memset(attackVisualVars.p,0,sizeof(AttackVisualStruct3)*ATTACKVISUAL_MAXVISUALS);
  ALLOCS(attackVisualVars.bytearray,ATTACKVISUAL_MAXVISUALS,106);
  for (u32 i=0;i<ATTACKVISUAL_MAXVISUALS;i++) {
    attackVisualVars.bytearray[i] = i;
  }
  attackVisualVars.iFreeVisual = 0;
}

// Starts an effect of attack type `type` on the target actor.
void CombatAttackVisuals::Add(playerData *target,u32 type){
  if (!target)
    CRASH(FILENAME,"!pVisual->pTarget\nTried to add a attack effect with no target!");
  if (attackVisualVars.iFreeVisual>=ATTACKVISUAL_MAXVISUALS)
    CRASH(FILENAME,"attackVisualVars.iFreeVisual >= ATTACKVISUAL_MAXVISUALS\nOut of attack visual space!");
  u32 borgIndex = GetAttackActor(type);
  if (borgIndex != -1) {
    u8 slot = attackVisualVars.bytearray[attackVisualVars.iFreeVisual];
    attackVisualVars.iFreeVisual++;
    AttackVisualStruct3 *p = attackVisualVars.p + slot;
    p->flag = 0;
    p->player = target;
    Vec3Copy(&(target->collision).pos,&p->pos);
    p->borg7 = loadBorg7(borgIndex,&gGlobals.gameVars.particleHead);
    playerData *actor = p->player;
    if (actor->borg7P == NULL) Actor::ChangeAppearance(actor,actor->borg7);
    SceneData *scene = p->borg7->sceneDat;
    Scene::SetFlag40(scene);
    Scene::SetFlag4(scene);
    Scene::SetModelTint(scene,COLOR_WHITE);
    scene->particleHead = &gGlobals.gameVars.particleHead;
    scene->locatorScene1 = p->player->borg7P->sceneDat;
    scene->locatorScene2 = NULL;
    Borg7_SetAnimation(p->borg7,5);
    p->flag |= 1;
  }
}



// Animates and draws the running effects; frees the ones that are done.
Gfx * CombatAttackVisuals::Render(Gfx *g,u32 delta){
  for (u32 i = 0; i < ATTACKVISUAL_MAXVISUALS; i++) {
    AttackVisualStruct3 *x = &attackVisualVars.p[i];
    if (x->flag & 1) {
      if (x->flag & 2) {
        Particle::UnsetSceneEmmiter(&gGlobals.gameVars.particleHead,x->borg7->sceneDat);
        FREEQB7(x->borg7);
        CLEAR(x);
        attackVisualVars.iFreeVisual--;
        attackVisualVars.bytearray[attackVisualVars.iFreeVisual] = i;
      }
      else {
        if (x->player) Vec3Copy(&(x->player->collision).pos,&x->pos);
        Borg7Header *b7 = x->borg7;
        SceneData *scene = b7->sceneDat;
        for (u32 j = 0; j < delta; j++) {
          if (scene->aniTime < b7->current->b6->dat->aniLength) Borg7_TickOnce(b7);
        }
        if (scene->aniTime < b7->current->b6->dat->aniLength) {
          Scene::MatrixASetPos(scene,(x->pos).x,(x->pos).y,(x->pos).z);
          g = Borg7_Render(g,b7);
        }
        else if (!Particle::SceneHasEmmiter(b7->sceneDat->particleHead,scene)) x->flag |= 2;
      }
    }
  }
  return g;
}



// An actor is removed: its effects stop following it.
void CombatAttackVisuals::FreePlayer(playerData *actor){
  if (attackVisualVars.p) {
    for(u32 i=0;i<ATTACKVISUAL_MAXVISUALS;i++) {
        AttackVisualStruct3 *p = &attackVisualVars.p[i];
      if (((p->flag & 1)) && (p->player == actor)) {
        p->player = NULL;
      }
    }
  }
}

// Frees all effects and the slots.
void CombatAttackVisuals::Free(){
  for (u32 i=0;i<ATTACKVISUAL_MAXVISUALS;i++) {
    AttackVisualStruct3 * p = &attackVisualVars.p[i];
    if ((p->flag&1)) FREEQB7(p->borg7);
  }
  N64memset(attackVisualVars.p,0,sizeof(AttackVisualStruct3)*ATTACKVISUAL_MAXVISUALS);
  HFREE(attackVisualVars.p,306);
  N64memset(attackVisualVars.bytearray,0,ATTACKVISUAL_MAXVISUALS);
  HFREE(attackVisualVars.bytearray,309);
  CLEAR(&attackVisualVars);
}

// The effect model (Borg7 index) of an attack type, or 0.
u32 CombatAttackVisuals::GetAttackActor(u32 type){
  u32 ret = 0;
  switch(type){
    case 0: ret = 0x1cfd; break;
    case 1: ret = 0x1be3; break;
    default:
    #if DEBUGVER
      Gsprintf("GetAttackActor(), Attack type %i is not defined!",type);
      CRASH(FILENAME,gGlobals.text);
    #endif
      break;
  }
  return ret;
}

