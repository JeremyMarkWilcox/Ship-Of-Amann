// =============================================================================
// Combat: weapon sounds
//
// Finds which combat entity an actor is, and that entity's weapon, armor and
// shield; picks the hit sound for a weapon from a table (two choices per
// weapon, one picked at random).
//
// Used by: the combat animations (actor hit sounds).
//
// ROM: 0x88080-0x88390 (Rev 1); yaml name "combat/sound" (split from
// "combat/gui")
// BUILD: combat/sound 88080   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "combat/CombatStruct.h"

// Combat entity number i (combatEnts is really the first of an array of
// entity pointers).
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// The combat entity number of an actor, or -1 (also outside combat).
s8 GetCombatEntityIndex(playerData *actor) {
  if (gGlobals.gameStateA != GameStateA_Combat) return -1;
  for(u16 i=0;i<gCombatP->EntCount;i++){
    if(actor==gGlobals.combatActors[i]) return i;
  }
  return -1;
}

// The item id of the actor's weapon, or 0.
ItemID get_some_weapon_id(playerData *actor) {
  s8 ind = GetCombatEntityIndex(actor);
  if (ind == -1) return 0;
  CharSheet *chara = CombatEnt(ind)->charSheetP;
  if (chara == NULL) return 0;
  if (chara->weapons == NULL) return 0;
  return chara->weapons->base.id;
}

// The item id of the actor's armor, or 0.
ItemID GetArmorItemID(playerData *actor) {
  s8 ind = GetCombatEntityIndex(actor);
  if (ind == -1) return 0;
  CharSheet *chara = CombatEnt(ind)->charSheetP;
  if (chara == NULL) return 0;
  if (chara->armor[0] == NULL) return 0;
  return chara->armor[0]->base.id;
}

// The item id of the actor's shield, or 0.
ItemID GetShieldItemID(playerData *actor) {
  s8 ind = GetCombatEntityIndex(actor);
  if (ind == -1) return 0;
  CharSheet *chara = CombatEnt(ind)->charSheetP;
  if (chara == NULL) return 0;
  if (chara->armor[1] == NULL) return 0;
  return chara->armor[1]->base.id;
}

// The hit sound of the actor's weapon (0: none). Row i of the table belongs to
// weapons_with_borg5[i]; one of its first two sounds is picked at random.
// (Table from the Rev 1 ROM: row 20 is 83, the pseudocode had 82.)
u16 GetWeaponHitSound(playerData *actor) {
  u16 sfxInds[][4]={
    {2,2,0,0},    {2,2,0,0},    {3,3,0,0},    {2,2,0,0},    {105,105,0,0},
    {106,106,0,0},{107,107,0,0},{107,107,0,0},{105,105,0,0},{106,106,0,0},
    {105,105,0,0},{106,106,0,0},{2,2,0,0},    {3,3,0,0},    {107,107,0,0},
    {107,107,0,0},{2,2,0,0},    {3,3,0,0},    {84,84,0,0},  {85,85,0,0},
    {83,83,0,0},  {84,84,0,0},  {83,83,0,0},  {84,84,0,0},  {83,83,0,0},
    {82,82,0,0},  {82,82,0,0},  {106,106,0,0},{106,106,0,0},{105,105,0,0},
    {105,105,0,0},{106,106,0,0},{107,107,0,0},{105,105,0,0},{106,106,0,0},
    {106,106,0,0},{2,2,0,0},    {107,107,0,0},{105,105,0,0},{105,105,0,0},
    {105,105,0,0},{106,106,0,0},{107,107,0,0},{105,105,0,0},{105,105,0,0},
    {106,106,0,0},{107,107,0,0},{106,106,0,0},{106,106,0,0},{105,105,0,0},
    {105,105,0,0},{106,106,0,0},{106,106,0,0},{106,106,0,0},{106,106,0,0},
    {107,107,0,0},{84,84,0,0},  {83,83,0,0},  {87,87,0,0},  {107,107,0,0},
    {90,90,0,0},  {87,87,0,0},  {104,104,0,0},{106,106,0,0},{105,105,0,0},
    {107,107,0,0},{0xffff,0xffff,0,0}
  };
  STACK_PAD(sfxInds);
  ItemID x = get_some_weapon_id(actor);
  if (x == 0) return 0;
  u8 ind = GETINDEX(x);
  for(u16 i=0;weapons_with_borg5[i]!=0xff;i++){
    if(weapons_with_borg5[i]==ind) return sfxInds[i][RAND.func(0,1)];
  }
  return 0;
}

