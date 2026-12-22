// =============================================================================
// Combat: the C-button menus
//
// In a battle, C-Down opens the menu of spells and skills (troubadour song,
// healing hands, herbs) and C-Up the menu of potions and spells stored in
// equipment. This file decides whether such a menu can open (what the active
// character has and can use), opens, runs, draws and closes it.
//
// Used by: combat controls (can_Combat_C_vert, combat_control_case_0x16/0x17)
// and the combat loop (Combat_TickCVertMenu / Combat_RenderCVertMenu each frame).
//
// The global gCombatCVertMenu belongs to this file but stays in the data block.
//
// ROM: 0x88790-0x891E0 (Rev 1); yaml name "combat/skillValues"
// BUILD: combat/skillValues 88790   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "combat/CombatStruct.h"
#include "ui/widgets/CombatScrollMenu.h"
#include "ui/widgets/textPopup.h"
#include "port/battle_info.h"   // PORT (N6): every spell listed, the costs shown
#include "port/mouse_menu.h"   // PORT (2026-12-22): a left click picks at once

// PORT: declared before use (defined below); const: it only passes the text on
BaseWidget * combat_text_No_use(const char *text);

BaseWidget* gCombatCVertMenu;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3DB0)

// Sets up the skill and item menus' values for a battle.
void init_combatSkill_itemValues(){
  init_combatSkillValues();
  init_combatItemValues();
}

// Does nothing.
void NOOP_80091404(){}

// C-Up/C-Down open a menu in the states where the player chooses an action.
bool can_Combat_C_vert(controller_aidyn *cont){
  switch(gGlobals.combatBytes[0]) {
  case CombatState_1:
  case CombatState_9:
  case CombatState_10:
  case CombatState_11:
  case CombatState_18:
  case CombatState_25:
    return combat_C_Up_Down(cont);
  }
  return false;
}

// State 22 (skills menu open): runs the menu; releasing C-Down closes it.
// PORT (2026-12-22): so does a left click in it (closing picks the highlighted entry), C-Down still held.
void combat_control_case_0x16(controller_aidyn *cont){
  if (Port_MouseBattleMenuPick()) {
    Combat_CloseCVertMenu();
    return;
  }
  gCombatCVertMenu->Control(cont);
  if (((cont->held | cont->pressed) & C_DOWN) == 0) Combat_CloseCVertMenu();
}

// State 23 (items menu open): runs the menu; releasing C-Up closes it.
// PORT (2026-12-22): or a left click, as above.
void combat_control_case_0x17(controller_aidyn *cont){
  if (Port_MouseBattleMenuPick()) {
    Combat_CloseCVertMenu();
    return;
  }
  gCombatCVertMenu->Control(cont);
  if (((cont->held | cont->pressed) & C_UP) == 0) Combat_CloseCVertMenu();
}

// Runs the open menu once per elapsed frame (unless the widget handler has it).
void Combat_TickCVertMenu(u16 delta) {
  if (((gCombatCVertMenu) &&(!IsWidgetInHandler(gGlobals.scene.widgetHandler,gCombatCVertMenu)))) {
    for(u16 i=0;i<delta;i++) {gCombatCVertMenu->Tick();}
  }
}

// Draws the open menu (unless the widget handler has it).
Gfx * Combat_RenderCVertMenu(Gfx *G,u16 delta){
  if ((gCombatCVertMenu) &&
     (!IsWidgetInHandler(gGlobals.scene.widgetHandler,gCombatCVertMenu))) {
    RSPFUNC6(G);
    return gCombatCVertMenu->Render(G,FULL_SCREENSPACE);
  }
  return G;
}

// C-Up opens the items menu, C-Down the skills menu. Returns true if one opened.
bool combat_C_Up_Down(controller_aidyn *cont){
  if ((cont->pressed & C_UP)){
    Combat_menu_C_Up();
    return true;
  }
  if ((cont->pressed & C_DOWN)) {
    combat_menu_C_down();
    return true;
  }
  return false;
}


// Opens the potions and item-spells menu, or a "none available" box.
void Combat_menu_C_Up(){
  s32 potions[17];
  STACK_PAD(potions);
  u8 gear[12];
  STACK_PAD(gear);
  s32 weapon;
  s32 armor;
  s32 shield;
  bool ok = false;
  Port_MouseBattleMenuPick();   // PORT (2026-12-22): a click left over from a menu that closed otherwise doesn't count
  CancelAction();
  gGlobals.combatBytes[0] = CombatState_23;
  bool hasPotions = hasUsablePotions(potions);
  bool hasGear = gear_has_spell(&weapon,&armor,&shield,gear);
  if ((hasPotions) || (hasGear)) ok = true;
  if (!ok) gCombatCVertMenu = combat_text_No_use("No potions or item spells available");
  else {
    gCombatCVertMenu = LoadCombatItems(weapon,armor,shield,gear,potions);
    gCombatCVertMenu->Tick();
  }
  playerData *actor = gGlobals.combatActors[gCombatP->current_Ent->index];
  if (actor) actor->ani_type = 0;
}

// Opens the spells and skills menu, or a "none available" box.
void combat_menu_C_down(){
  u8 spells[64];
  bool ok = false;
  s32 troub = 0;
  s32 hands = 0;
  s32 herbs = 0;
  Port_MouseBattleMenuPick();   // PORT (2026-12-22): as above
  CancelAction();
  gGlobals.combatBytes[0] = CombatState_22;
  bool hasSkills = can_perform_or_heal(&troub,&hands,&herbs);
  u8 hasSpells = can_use_spell(spells);
  if ((hasSkills) || (hasSpells)) ok = true;
  if (!ok) gCombatCVertMenu = combat_text_No_use("No spells or skills available");
  else {
    gCombatCVertMenu = InitCombatSkillsMenu(spells,troub,hands,herbs);
    gCombatCVertMenu->Tick();
  }
  playerData *actor = gGlobals.combatActors[gCombatP->current_Ent->index];
  if (actor) actor->ani_type = 0;
}

// Closes the menu and goes back to choosing an action.
void Combat_CloseCVertMenu(){
  gGlobals.combatBytes[0] = CombatState_1;
  if (IsWidgetInHandler(gGlobals.scene.widgetHandler,gCombatCVertMenu)) {
    gCombatCVertMenu->SetState(WidgetS_Closing);
    gCombatCVertMenu = NULL;
  }
  else {
    if (gCombatCVertMenu) delete gCombatCVertMenu;
    gCombatCVertMenu = NULL;
  }
}

// Fills list[potion] with the inventory slot of each potion the active
// character can drink (-1: none). Returns true if there is one.
bool hasUsablePotions(s32 *list){
  bool ret = false;
  u32 i = 0;
  PartyInventory *inv = PARTY->Inventory;
  for (i = 0; i < 17; i++) list[i] = -1;
  u32 quant = inv->GetMaxQuantity();
  for (i = 0; i < quant; i++) {
    Inventory_item *it = inv->GetItemEntry(i);
    if (it) {
      ItemID id = it->base.id;
      if (ITEMIDTYPE(id) == DB_POTION) {
        u32 index = GETINDEX(id);
        if ((POTION_HEALING <= index) && (index != POTION_STEALTH) &&
            (gCombatP->current_Ent->CanUsePotion(index))) {
          ret = true;
          list[index] = i;
        }
      }
    }
  }
  return ret;
}

// Which equipped items have spell charges left (weapon, armor, shield, the
// 12 gear slots). Returns true if any has.
bool gear_has_spell(s32 *wep,s32 *armor,s32 *shield,u8 *gear){
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  *wep = 0;
  *armor = 0;
  *shield = 0;
  N64memset(gear,0,0xc);
  bool ret = false;
  if (equip_has_spell(&chara->weapons->base)) {
    ret = true;
    *wep = true;
  }
  if (equip_has_spell(&chara->armor[0]->base)) {
    ret = true;
    *armor = true;
  }
  if (equip_has_spell(&chara->armor[1]->base)) {
    ret = true;
    *shield = true;
  }
  for (u32 i = 0; i < 12; i++) {
    if (equip_has_spell(&chara->pItemList->pItem[i]->base)) {
      ret = true;
      gear[i] = true;
    }
  }
  return ret;
}

// Which skills the active character can use in battle (troubadour song,
// healing hands, herbs). Returns true if any.
bool can_perform_or_heal(s32 *troub,s32 *hands,s32 *herb){
  bool ret = false;
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  *troub = false;
  *hands = false;
  *herb = false;
  if (chara->Skills->getModdedSkill(SKILL_Troubador)) {
    *troub = true;
    ret = true;
  }
  if (Port_BattleInfoOn() && chara->Skills->getModdedSkill(SKILL_Healer)) {
    // PORT (U103): SHOWN lists both healer entries whenever the member has the skill: the menu dims (and refuses) one
    // the member can't pay now, at its real cost (as shipped Lay On Hands hid below 11 - skill Stamina, though it
    // costs 3, and Heal With Herbs hid without a herb)
    *hands = true;
    *herb = true;
    return true;
  }
  if (Entity::HealHandsCheck(chara)) {
    *hands = true;
    ret = true;
  }
  if (Entity::HealHerbsCheck(chara)) {
    *herb = true;
    ret = true;
  }
  return ret;
}

// Marks the spells the active character can cast now (ingredient in the
// inventory; Photosynthesis not at night). Returns true if any.
u8 can_use_spell(u8 *spells){
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  PartyInventory *inv = PARTY->Inventory;
  N64memset(spells,0,SpellInd_TOTAL);
  SpellBook *book = chara->spellbook;
  u8 ret = false;
  if (book == NULL) return false;
  if (book->count == 0) return false;
  for (u32 i = 0; i < book->count; i++) {
    SpellInstance *sp = book->spells[i];
    if ((sp) &&
        ((sp->cost == SPELLUSE_NONE) || Port_BattleInfoOn() || (inv->HasItem(TempSpell::GetIngredient(sp)))) &&   // PORT (N6): SHOWN lists a spell without its ingredient too (dimmed; the cast says what is missing)
        ((TerrainPointer->partOfDay != TIME_NIGHT) || (GETINDEX((sp->base).id) != SpellInd_Photosynthesis))) {
      ret = true;
      spells[i] = true;
    }
  }
  return ret;
}

// True if the item has spell charges left.
bool equip_has_spell(ItemInstance *item){
  if (item == NULL) return false;
  else if (item->spellCharge == NULL) return false;
  else return item->spellCharge->Charges != 0;
}

// A centred text box that tells the player nothing can be used.
BaseWidget * combat_text_No_use(const char *text){
  Color32 colA;
  STACK_PAD(colA);
  Color32 colB;
  STACK_PAD(colB);
  Color32 *a = &colA;
  a->R = 0xE1;
  a->G = 0xE1;
  a->B = 0xE1;
  a->A = 0xFF;
  colB.R = 50;
  colB.G = 50;
  colB.B = 50;
  colB.A = 150;
  BaseWidget *w = TextBox_Centered(text,0x96,a,&colB,true);
  w->AButtonFunc = NULL;
  w->BButtonFunc = NULL;
  w->CDownButtonFunc = NULL;
  w->CUpButtonFunc = NULL;
  return w;
}

// True if the widget is in the widget handler's list.
bool IsWidgetInHandler(WidgetHandler *handle,BaseWidget *wTarget){
  for (BaseWidget *w = handle->head; w != NULL; w = w->siblingR) {
    if (w == wTarget) return true;
  }
  return false;
}

