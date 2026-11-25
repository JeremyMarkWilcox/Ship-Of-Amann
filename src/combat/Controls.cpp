// =============================================================================
// Combat: controller input during battle
//
// Reads the controller each frame of a battle and turns presses into combat
// actions: moving the active character, choosing targets for attacks and
// spells, cancelling an action, ending the turn, pausing and the combat camera.
// What a button does depends on the combat state in gGlobals.combatBytes[0]
// (combat_controls_caseSwitch picks the handler).
//
// Used by: the combat loop (combat_controls() once per frame).
//
// The global CombatPlayerTurnFlag belongs to this file but stays in the data
// block for now (declared extern below).
//
// Matching notes: the ROM tests several states and flags the other way round
// from the old pseudocode (e.g. `if (!found) cancel...` first); 64-byte stack
// slots for the vec2f locals (STACK_PAD); pointer locals for &move / &dir
// where the ROM keeps the address in a register.
//
// ROM: 0x84630-0x85D70 (Rev 1); yaml name "combat/controls" (the combat
// markers that followed it in the yaml piece are their own file, Markers.cpp)
// BUILD: combat/controls 84630   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "port/port_log.h"
#include "port/mouse_menu.h"   // PORT (U46e)
#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/markers.h"

// set when the player's turn should end (stays in the data block for now)
u32 CombatPlayerTurnFlag;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D60)

// smaller / larger of two values (macros: an argument may be evaluated twice,
// as in the ROM)
#define CTRL_MIN(a,b) ((a) < (b) ? (a) : (b))
#define CTRL_MAX(a,b) ((a) < (b) ? (b) : (a))

// Combat entity number i (combatEnts is really the first of an array of
// entity pointers; the same helper as the other combat files).
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// Once per frame: hands each new controller input to the state's handler
// (only the first one that acts). Returns how many inputs there were (1-6),
// or 1. When the player's turn ended, refreshes the target lists.
u8 combat_controls(){
  CombatEntity *ent;
  bool done;
  u8 delta;
  controller_aidyn *cont;

  delta = 0;
  done = false;
  while(Controller::GetInput(&cont,0)) {
    delta++;
    if (((gGlobals.screenFadeMode == ScreenFade_None) && (!can_Combat_C_vert(cont))) &&
       (done == false)) {
      done = combat_controls_caseSwitch(cont,delta);
      N64Print::Toggle(&gGlobals.DebugQueue,cont);
    }
  }
  if (delta) {
    if (delta > 6) delta = 6;
    return delta;
  }
  if (CombatPlayerTurnFlag) {
    ent = gCombatP->current_Ent;
    CombatPlayerTurnFlag = 0;
    if (ent->aiP == NULL) {
      if (gGlobals.combatBytes[0] == CombatState_9) return 1;
      if (gGlobals.combatBytes[0] == CombatState_18) return 1;
      if (gGlobals.combatBytes[0] == CombatState_10) return 1;
    }
    Targets_Start(gCombatP->substruct2,ent);
    Targets_Start(gCombatP->substruct2 + 1,ent);
  }
  return 1;
}

// Cancels the current action; when it was an attack (state 9), shows the
// weapon again.
void CancelAction(){
  bool wasAttack = gGlobals.combatBytes[0] == CombatState_9;
  cancel_combat_action();
  if (wasAttack) gCombatP->current_Ent->ShowWeaponFlask();
}

// Back to state 1 (choose an action): clears the medic/herbs flags, puts the
// spell marker on the character, refreshes the target lists and gives the
// camera back to the character.
void cancel_combat_action(){
  if (gGlobals.combatBytes[0] != CombatState_1) {
    CombatEntity *ent = gCombatP->current_Ent;
    gGlobals.combatBytes[0] = CombatState_1;
    ent->UnsetFlag(COMBATENT_MEDIC);
    ent->UnsetFlag(COMBATENT_HERBS);
    (gCombatP->SpellMarkerPos).x = ent->GetCoordX();
    (gCombatP->SpellMarkerPos).y = ent->GetCoordY();
    Targets_Start(gCombatP->substruct2,ent);
    Targets_Start(gCombatP->substruct2 + 1,ent);
    if (gGlobals.combatActors[ent->index] != NULL) {
      GiveCameraToPlayer(gGlobals.combatActors[ent->index]);
    }
  }
}

// START opens the pause menu (state 14); B, Z or L cancel the action.
// Returns true if the input was used.
bool LZBStart_to_cancel_Turn(controller_aidyn *cont){
  if ((cont->pressed & START_BUTTON) && (renderTicker_GreaterThan3(gCombatP))) {
    gCombatP->renderTicker = 0;
    setCombatCameraMode(0);
    if (gCombatP->current_Ent) giveCameratoThisPlayer(gCombatP->current_Ent->index);
    gGlobals.combatBytes[0] = CombatState_14;
    gGlobals.combatBytes[1] = CombatState_1;
    gGlobals.pause.isCombatPause = false;
    return true;
  }
  if ((cont->pressed & (B_BUTTON|Z_BUTTON|L_BUTTON))) {
    cancel_combat_action();
    return true;
  }
  return false;
}

// START (after a short delay) opens the menu. Returns true if it did.
bool combat_control_press_start(controller_aidyn *cont){
  if ((cont->pressed & START_BUTTON) && (renderTicker_GreaterThan3(gCombatP))) {
    gCombatP->renderTicker = 0;
    PauseCombat();
    return true;
  }
  return false;
}

// While the Sense Aura window is open, any button closes it and ends the turn.
bool CloseSenseAura(controller_aidyn *cont){
  if (gCombatP->SenseAuraWidget == NULL) return false;
  if (cont->pressed == 0) return false;
  gCombatP->SenseAuraWidget->SetState(WidgetS_Closing);
  gCombatP->SenseAuraWidget = NULL;
  gCombatP->current_Ent->EndTurn();
  return true;
}

// Ends the turn of a player-controlled character.
void EndPlayerTurn(){
  if (!gCombatP->current_Ent->aiP) {
    gCombatP->current_Ent->EndTurn();
    CombatPlayerTurnFlag = 0;
  }
}

// Starts casting the character's spell: state 11 (aim with the spell marker)
// for area spells (aspect flag 0x10), else state 10 (choose a target).
void StartCasting(void){
  SpellInstance *spell;
  CombatEntity *ent = gCombatP->current_Ent;
  if (((!ent->aiP) && (ent->charSheetP)) &&
     (spell = Entity::GetSpell(ent->charSheetP), spell != NULL)) {
    u8 *state = &gGlobals.combatBytes[0];
    if ((spell->aspect_flag & 0x10)) *state = CombatState_11;
    else {
      *state = CombatState_10;
      Targets_MenuSpell(gCombatP->substruct2 + 1,ent);
    }
  }
}

// Confirms the spell target (state 10): the last selected entity becomes the
// target; the caster turns to it (or state 6 when it targets itself).
// Nothing selected: cancel.
void ConfirmSpellTarget(void){
  bool found = false;
  clear_ArrayA(gCombatP->substruct2 + 1);
  clear_combat_substruc2(gCombatP->substruct2);
  for(u16 i=0;i<gCombatP->EntCount;i++){
    if (gCombatP->substruct2[1].chosen[i]){
        gCombatP->some_index=i;
        found=true;
    }
  }
  if (!found) {
    cancel_combat_action();
    return;
  }
  CombatEntity *ent = gCombatP->current_Ent;
  if (gGlobals.combatActors[ent->index]){
    GiveCameraToPlayer(gGlobals.combatActors[ent->index]);
  }
  ent->charSheetP->spellVal = 0;
  if (gCombatP->some_index != ent->index)
    ent->FaceTarget(CombatEnt(gCombatP->some_index));
  else gGlobals.combatBytes[0] = CombatState_6;
}

// Confirms the attack target (state 9 / 18): the caster turns to it, or state 6
// when it targets itself.
void ConfirmAttackTarget(void){
  bool found = false;
  for(u16 i=0;i<gCombatP->EntCount;i++){
    if (gCombatP->substruct2[0].chosen[i]){
        gCombatP->some_index=i;
        found=true;
    }
  }
  if (found) {
    clear_combat_substruc2(gCombatP->substruct2 + 1);
    clear_ArrayA(gCombatP->substruct2);
    CombatEntity *ent = gCombatP->current_Ent;
    if (gGlobals.combatActors[ent->index] != NULL) {
      GiveCameraToPlayer(gGlobals.combatActors[ent->index]);
    }
    if (gCombatP->some_index != ent->index)
      ent->FaceTarget(CombatEnt(gCombatP->some_index));
    else gGlobals.combatBytes[0] = CombatState_6;
  }
}

// Confirms an area spell at the spell marker (state 11). Teleportation also
// needs a free spot there.
void ConfirmAreaSpell(){
  u8 i;
  bool found;
  CombatEntity *ent = gCombatP->current_Ent;
  clear_combat_substruc2(gCombatP->substruct2);
  clear_ArrayA(gCombatP->substruct2 + 1);
  i = 0;
  found = false;
  for(i=0;i<gCombatP->EntCount;i++){
    if (gCombatP->substruct2[1].chosen[i]){
        gCombatP->some_index=i;
        found=true;
    }
  }
  SpellInstance *spell = Entity::GetSpell(ent->charSheetP);
  if (((spell == NULL) || ((spell->base).id != SpellList[SpellInd_Teleportation] + (DB_SPELL << 8))) ||
     (some_combat_proximity_check(gCombatP,ent->charSheetP->ID,(gCombatP->SpellMarkerPos).x,
                         (gCombatP->SpellMarkerPos).y))) {
    if (!found) cancel_combat_action();
    else {
      ent->charSheetP->spellVal = 0;
      if (gCombatP->some_index != ent->index)
        ent->FaceTarget(CombatEnt(gCombatP->some_index));
      else gGlobals.combatBytes[0] = CombatState_6;
    }
  }
}

// State 9 (choose an attack target): A confirms, left/right pick the target.
void combat_control_case_9(controller_aidyn *cont){
  if (LZBStart_to_cancel_Turn(cont)) gCombatP->current_Ent->ShowWeaponFlask();
  else if ((cont->pressed & A_BUTTON)) ConfirmAttackTarget();
  else StepAttackTarget(cont->pressed,gCombatP->substruct2,gCombatP->current_Ent);
}

// Turns ent to face the list's current target and gives the camera to the target.
void TurnToListTarget(CombatSubstructB *list,CombatEntity *ent){
  CombatEntity *target;
  vec2f dir;
  STACK_PAD(dir);
  if ((list->maxChosen < 2) &&
     (target = CombatEnt(list->cursor), target != ent)) {
    dir.x = ent->GetCoordX() - target->GetCoordX();
    dir.y = ent->GetCoordY() - target->GetCoordY();
    Vec2Normalize(&dir);
    Actor::SetFacing(gGlobals.combatActors[ent->index],dir.x,dir.y);
    if (gGlobals.combatActors[target->index])
      GiveCameraToPlayer(gGlobals.combatActors[target->index]);
  }
}

// Left/right step through the attack targets.
void StepAttackTarget(u32 button,CombatSubstructB *list,CombatEntity* ent){
  bool moved = false;
  if (button & (ANA_LEFT|D_LEFT)) {
    Targets_MoveCursor(gCombatP->substruct2,1);
    moved = true;
  }
  if (button & (ANA_RIGHT|D_RIGHT)) {
    Targets_MoveCursor(gCombatP->substruct2,-1);
    moved = true;
  }
  if (moved) {
    Port_MouseBattleAimByPad();   // PORT (U46e): the camera follows again
    TurnToListTarget(list,ent);
  }
}

// State 10 (choose a spell target): A confirms, left/right pick the target.
void combat_control_case_0xa(controller_aidyn *cont){
  if (!LZBStart_to_cancel_Turn(cont)) {
    u32 button = cont->pressed;
    if ((button & A_BUTTON)) ConfirmSpellTarget();
    else {
      bool moved = false;
      if (button & (ANA_LEFT|D_LEFT)) {
        Targets_MoveCursorSingle(gCombatP->substruct2 + 1,1);
        moved = true;
      }
      if (button & (ANA_RIGHT|D_RIGHT)) {
        Targets_MoveCursorSingle(gCombatP->substruct2 + 1,-1);
        moved = true;
      }
      if (moved) {
        Port_MouseBattleAimByPad();   // PORT (U46e)
        TurnToListTarget(gCombatP->substruct2 + 1,gCombatP->current_Ent);
      }
    }
  }
}

// Turns the joystick into a direction on the ground, relative to the camera.
// Returns false when the stick is centred.
bool adjust_camera_joystick(controller_aidyn *cont,vec2f *out){
  vec2f dir;
  STACK_PAD(dir);
  vec2f perp;
  STACK_PAD(perp);
  float x = -cont->joy_x;
  float y = cont->joy_y;
  bool ret;
  if ((x == 0.0f) && (y == 0.0f)) ret = false;
  else {
    vec2f *d = &dir;
    CLEAR(d);
    CLEAR(&perp);
    dir.x = ((PHANDLE.camera)->rotationXZ).x;
    dir.y = ((PHANDLE.camera)->rotationXZ).y;
    Vec2Normalize(d);
    perp.x = dir.y;
    perp.y = -dir.x;
    out->x = x * dir.y + y * dir.x;
    out->y = x * perp.y + y * dir.y;
    Vec2Normalize(out);
    ret = true;
  }
  return ret;
}

// Moves the spell marker with the joystick, inside the battlefield and at most
// `range` from the caster. Returns true if it moved.
bool MoveSpellMarker(controller_aidyn *cont,u16 range){
  vec2f move;
  STACK_PAD(move);
  vec2f pos;
  STACK_PAD(pos);
  vec2f dir;
  STACK_PAD(dir);
  vec2f actorPos;
  STACK_PAD(actorPos);
  CombatEntity *ent = gCombatP->current_Ent;
  vec2f *m = &move;
  CLEAR(m);
  if (!adjust_camera_joystick(cont,m)) return false;
  Vec2Scale(m,0.8f);
  pos.x = (gCombatP->SpellMarkerPos).x + move.x;
  pos.y = (gCombatP->SpellMarkerPos).y + move.y;
  pos.x = CTRL_MAX(CTRL_MIN(pos.x,(float)get_byte_A_min1(&gCombatP->substruct)),0.0f);
  pos.y = CTRL_MAX(CTRL_MIN(pos.y,(float)get_combatSubstruct_byte_B_min1(&gCombatP->substruct)),0.0f);
  if ((pos.x == (gCombatP->SpellMarkerPos).x) && (pos.y == (gCombatP->SpellMarkerPos).y)) return false;
  playerData *actor = gGlobals.combatActors[ent->index];
  if (actor == NULL) return false;
  Vec2Set(&actorPos,(actor->collision).pos.x,(actor->collision).pos.z);
  Vec2Set(&dir,pos.x - actorPos.x,pos.y - actorPos.y);
  float len = Vec2Normalize(&dir);
  if (len < 0.0f) len = CTRL_MAX(len,(float)range);
  else len = CTRL_MIN((float)range,len);
  Vec2Scale(&dir,len);
  (gCombatP->SpellMarkerPos).x = dir.x + actorPos.x;
  (gCombatP->SpellMarkerPos).y = dir.y + actorPos.y;
  return true;
}

// State 11 (aim an area spell): A confirms, the stick moves the marker within
// the spell's range.
void combat_control_case_0xb(controller_aidyn *cont,u8 firstInput){
  if (!LZBStart_to_cancel_Turn(cont)) {
    if ((cont->pressed & A_BUTTON)) ConfirmAreaSpell();
    else if (firstInput == 1) {
      CombatEntity *ent = gCombatP->current_Ent;
      SpellInstance *spell = Entity::GetSpell(ent->charSheetP);
      if (MoveSpellMarker(cont,(u8)(spell->range * Entity::CheckSpellWizard(ent->charSheetP,spell)))) {
        Port_MouseBattleAimByPad();   // PORT (U46e)
        Targets_Start(gCombatP->substruct2 + 1,ent);
      }
    }
  }
}

// Selects the entity nearest the spell marker (within 1 unit), if any.
void SelectNearMarker(CombatSubstructB *list){
  vec2f markerPos;
  STACK_PAD(markerPos);
  vec2f playerPos;
  STACK_PAD(playerPos);
  Vec2Set(&markerPos,(gCombatP->SpellMarkerPos).x,(gCombatP->SpellMarkerPos).y);
  clear_substruct2_arrayB(list);
  list->chosenCount = 0;
  float proxMin = 2.0f;
  for(u16 i=0;i<gCombatP->EntCount;i++){
    if (list->canTarget[i]) {
      CombatEntity* ent = CombatEnt(i);
      if ((ent) && (gGlobals.combatActors[ent->index])) {
        playerData *actor = gGlobals.combatActors[ent->index];
        Vec2Set(&playerPos,(actor->collision).pos.x,(actor->collision).pos.z);
        float dist = Vec2Dist(&playerPos,&markerPos);
        if (!(dist > 1.0f) && !(dist > proxMin)) {
          clear_substruct2_arrayB(list);
          proxMin = dist;
          list->chosen[i] = true;
          list->chosenCount = 1;
        }
      }
    }
  }
}

// State 18 (throwing, shooting): A confirms, C-left/C-right pick a target, the stick
// moves the marker within the weapon's range.
// PORT (S12, Jeremy 2026-11-02): the stick's and the D-pad's left / right step through the targets as the C
// buttons do (the pad had no C-left / C-right), as in the attack and spell targeting (states 9, 10); the free-aim
// marker (the stick moving it, the fighter within 1 unit of it chosen) is gone: it could only pick a fighter.
void combat_control_case_0x12(controller_aidyn *cont,u8 firstInput){
  if (!LZBStart_to_cancel_Turn(cont)) {
    u32 button = cont->pressed;
    if ((button & A_BUTTON)) ConfirmAttackTarget();
    else {
      bool moved = false;
      CombatSubstructB *sub = gCombatP->substruct2;
      CombatEntity *ent = gCombatP->current_Ent;
      if (button & (C_LEFT|D_LEFT|ANA_LEFT)) {   // PORT (S12): and the D-pad's and the stick's
        Targets_MoveCursorMarker(sub,1);
        moved = true;
      }
      if (button & (C_RIGHT|D_RIGHT|ANA_RIGHT)) {
        Targets_MoveCursorMarker(sub,-1);
        moved = true;
      }
      if (moved) {
        Port_MouseBattleAimByPad();   // PORT (U46e)
        Port_Log("battle: throw target -> fighter %u", sub->cursor);   // PORT (S12)
        TurnToListTarget(sub,ent);
        playerData *actor = gGlobals.combatActors[CombatEnt(sub->cursor)->index];
        if (actor) {
          (gCombatP->SpellMarkerPos).x = (actor->collision).pos.x;
          (gCombatP->SpellMarkerPos).y = (actor->collision).pos.z;
        }
      }
      (void)firstInput;   // PORT (S12): no free aim (was: the stick moved the marker, SelectNearMarker)
    }
  }
}

// When the character moved near the Shadow, redraws the movement markers
// around its new position.
void movement_checking_shadow(CombatEntity *ent,playerData *actor){
  if (((ent->moveRange != 1) && ((u8)gGlobals.ShadowIndex != 0xFF)) &&
     (IsNearShadow(ent))) {
    ent->SetMovementRange();
    Actor::SetCombatMove(actor,&(actor->collision).pos,(float)ent->moveRange);
    float oldX = ent->GetCoord2X();
    float oldY = ent->GetCoord2Y();
    ent->SetCoords2((actor->collision).pos.x,(actor->collision).pos.z);
    CombatMarkers::Create(ent);
    ent->SetCoords2(oldX,oldY);
  }
}

// State 1 (the player's character chooses what to do): walk with the stick,
// A attacks (or throws), Z/L end the turn, START pauses.
bool combat_control_case_1(controller_aidyn *cont){
  CombatEntity *ent;
  playerData *actor;

  if ((cont->pressed & START_BUTTON) && (renderTicker_GreaterThan3(gCombatP))) {
    gCombatP->renderTicker = 0;
    setCombatCameraMode(0);
    gGlobals.combatBytes[0] = CombatState_14;
    return true;
  }
  ent = gCombatP->current_Ent;
  if (ent->aiP != NULL) {
    gGlobals.combatBytes[0] = CombatState_8;
    return false;
  }
  actor = gGlobals.combatActors[ent->index];
  if (actor) Actor::Move(actor,cont);
  ent->UpdateFromActor();
  if ((cont->held & R_BUTTON)) return false;
  if ((cont->joy_x != 0.0f) || (cont->joy_y != 0.0f)) {
    movement_checking_shadow(ent,actor);
    return false;
  }
  if ((cont->pressed & A_BUTTON) &&
     (Targets_Start(gCombatP->substruct2,ent), gCombatP->substruct2[0].targetCount != 0)) {
    gGlobals.combatBytes[0] = CombatState_9;
    if ((ent->throwingFlag != 0) && (!ent->Flag89())) {
      gGlobals.combatBytes[0] = CombatState_18;
      Targets_MenuWeaponMarker(gCombatP->substruct2,ent);
      return false;
    }
    Targets_MenuWeapon(gCombatP->substruct2,ent);
    actor = gGlobals.combatActors[gCombatP->substruct2[0].cursor];
    if (actor) GiveCameraToPlayer(actor);
    return false;
  }
  if ((cont->pressed & (Z_BUTTON|L_BUTTON))) EndPlayerTurn();
  return false;
}

// State 5: A makes the character act (if it can move).
void combat_control_case_5(controller_aidyn *cont,u8 x){
  playerData *actor;
  if ((((!combat_control_press_start(cont)) && ((cont->pressed & A_BUTTON))) && (gCombatP->current_Ent)) &&
     ((actor = gGlobals.combatActors[gCombatP->current_Ent->index], actor != NULL &&
      ((actor->flags & ACTOR_CANMOVE) != 0)))) {
    FinishOrders(actor);
  }
}

// State 6: lets the character turn (if it can rotate).
void combat_control_case_6(controller_aidyn *cont,u8 x){
  if (!combat_control_press_start(cont)){
    CombatEntity *ent=gCombatP->current_Ent;
    if((ent)&&(gGlobals.combatActors[ent->index])&&(gGlobals.combatActors[ent->index]->flags & ACTOR_CANROTATE))
    ent->SetPlayerRotate();
  }
}

// Debug cheat R+Z+A+B: win the battle. Empty in the retail ROM.
bool RZBA_end_combat(controller_aidyn *cont){
  #if DEBUGVER
  u32 BVar1 = cont->held;
  if (((BVar1 & R_BUTTON)) && (BVar1 != 0)) {
    if ((BVar1 & (A_BUTTON|Z_BUTTON)) != (A_BUTTON|Z_BUTTON)) {
      return false;
    }
    if (((cont->pressed & B_BUTTON)) && (true)) {
      switch(gGlobals.combatBytes[0]) {
      case CombatState_0:
      case CombatState_9:
      case CombatState_10:
      case CombatState_11:
      case CombatState_12:
      case CombatState_13:
      case CombatState_14:
      case CombatState_15:
      case CombatState_16:
      case CombatState_17:
      case CombatState_18:
      case CombatState_20:
      case CombatState_21:
      case CombatState_22:
      case CombatState_23:
      case CombatState_31:
        return true;
      case CombatState_1:
      case CombatState_2:
      case CombatState_3:
      case CombatState_4:
      case CombatState_5:
      case CombatState_6:
      case CombatState_7:
      case CombatState_8:
      case CombatState_19:
      case CombatState_24:
        CombatTurn::EnemiesDead(&gCombatP->turn);
        return true;
      }
    }
  }
  #endif
  return false;
}

// State 25: A plays the troubadour song.
void combat_control_case_0x19(controller_aidyn *cont){
  if ((!LZBStart_to_cancel_Turn(cont)) && ((cont->pressed & A_BUTTON))) {
    gCombatP->current_Ent->Troubadour();
  }
}

// Hands one controller input to the handler of the current combat state.
bool combat_controls_caseSwitch(controller_aidyn *cont,u8 inputCount){
  CombatPlayerTurnFlag = 1;
  if (RZBA_end_combat(cont)) return false;
  if ((cont->pressed & C_LEFT) != 0) gCombatGuiUnusedToggle ^= 1;
  if (gCombatP->reinforcmentsWillFlee != 0) return false;
  if (CloseSenseAura(cont)) return false;
  switch(gGlobals.combatBytes[0]) {
  case CombatState_1:
    return combat_control_case_1(cont);
  case CombatState_2:
  case CombatState_3:
  case CombatState_4:
  case CombatState_7:
  case CombatState_8:
  case CombatState_24:
  case CombatState_26:
    combat_control_press_start(cont);
    break;
  case CombatState_5:
    combat_control_case_5(cont,inputCount);
    break;
  case CombatState_6:
    combat_control_case_6(cont,inputCount);
    break;
  case CombatState_9:
    combat_control_case_9(cont);
    break;
  case CombatState_10:
    combat_control_case_0xa(cont);
    break;
  case CombatState_11:
    combat_control_case_0xb(cont,inputCount);
    break;
  case CombatState_18:
    combat_control_case_0x12(cont,inputCount);
    break;
  case CombatState_22:
    combat_control_case_0x16(cont);
    break;
  case CombatState_23:
    combat_control_case_0x17(cont);
    break;
  case CombatState_25:
    combat_control_case_0x19(cont);
    break;
  case CombatState_0:
  case CombatState_31:
    break;
  }
  return false;
}

