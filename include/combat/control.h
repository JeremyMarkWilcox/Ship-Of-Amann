// Combat controls: the player's menus and choices during a fighter's turn.
// Code: src/combat/Controls.cpp, src/combat/ui/CVertMenus.cpp

#pragma once

#include "ui/widgets/WidgetChoiceDia.h"
#include "combat/substructB.h"
#include "gameclasses/PlayerData.h"
class WidgetHandler;
class BaseWidget;

//Combat/control.cpp

u8 combat_controls();
void CancelAction();
void cancel_combat_action();
bool LZBStart_to_cancel_Turn(controller_aidyn *cont);
bool combat_control_press_start(controller_aidyn *cont);
bool CloseSenseAura(controller_aidyn *cont);
void EndPlayerTurn();
void StartCasting();
void ConfirmSpellTarget();
void ConfirmAttackTarget();
void ConfirmAreaSpell();
void combat_control_case_9(controller_aidyn *cont);
void TurnToListTarget(CombatSubstructB *list, CombatEntity *ent);
void StepAttackTarget(u32 button, CombatSubstructB *list, CombatEntity* ent);
void combat_control_case_0xa(controller_aidyn *cont);
bool adjust_camera_joystick(controller_aidyn *cont, vec2f *out);
bool MoveSpellMarker(controller_aidyn *cont, u16 range);
void combat_control_case_0xb(controller_aidyn *cont, u8 firstInput);
void SelectNearMarker(CombatSubstructB *list);
void combat_control_case_0x12(controller_aidyn *cont, u8 firstInput);
void movement_checking_shadow(CombatEntity *ent, playerData *actor);
bool combat_control_case_1(controller_aidyn *cont);
void combat_control_case_5(controller_aidyn *cont,u8 x);
void combat_control_case_6(controller_aidyn *cont,u8 x);
bool RZBA_end_combat(controller_aidyn *cont);
void combat_control_case_0x19(controller_aidyn *cont);
bool combat_controls_caseSwitch(controller_aidyn *cont, u8 inputCount);

//Combat/CVertMenus.cpp

void init_combatSkill_itemValues();
void NOOP_80091404();
bool can_Combat_C_vert(controller_aidyn *cont);
void combat_control_case_0x16(controller_aidyn *cont);
void combat_control_case_0x17(controller_aidyn *cont);
void Combat_TickCVertMenu(u16 delta);
Gfx * Combat_RenderCVertMenu(Gfx *G,u16 delta);
bool combat_C_Up_Down(controller_aidyn *cont);
void Combat_menu_C_Up();
void combat_menu_C_down();
void Combat_CloseCVertMenu();
bool hasUsablePotions(s32 *list);
bool gear_has_spell(s32 *wep,s32 *armor,s32 *shield,u8 *gear);
bool can_perform_or_heal(s32 *troub,s32 *hands,s32 *herb);
u8 can_use_spell(u8 *spells);
bool equip_has_spell(ItemInstance *item);
bool IsWidgetInHandler(WidgetHandler *handle,BaseWidget *wTarget);