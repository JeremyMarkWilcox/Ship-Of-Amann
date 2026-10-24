// =============================================================================
// Widget: the combat items menu (C-Up)
//
// The scroll menu that opens with C-Up in a battle: the potions the active
// character can drink, then its equipment with spell charges left (weapon,
// shield, armor, gear). Choosing a potion drinks it; choosing an item casts
// its spell. The menu remembers the last choice per party member.
//
// Used by: combat/skillValues (Combat_menu_C_Up).
//
// The global gCombatItemSelections belongs to this file but stays in the
// data block for now.
//
// ROM: 0x89BA0-0x8A2B0 (Rev 1); yaml name "widget/CombatItems"
// BUILD: widget/CombatItems 89ba0   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "ui/widgets/CombatScrollMenu.h"
#include "combat/CombatStruct.h"

s8 gCombatItemSelections[16];  // PORT: was extern (N64 data block). initial values from ROM 0xE3DD0, filled at start-up (port/data_image.h) (size from the N64 layout)

// Opens the items menu (note: the menu takes armor before shield).
WidgetCombatItems * LoadCombatItems(s32 showWeapon,s32 showShield,s32 ShowArmor,u8 *gear,s32 *potions){
  return new WidgetCombatItems(showWeapon,ShowArmor,showShield,gear,potions);
}

// Forgets the last choice of every party member (start of a battle).
void init_combatItemValues(void) {
  for(u32 i=0;i<4;i++){
    gCombatItemSelections[i]=0xff;
  }
}

// A potion was chosen: drink it (pick a target; state 9).
BaseWidget * CombatItems_PotionChosen(BaseWidget *w0,BaseWidget *choice){
  CombatEntity *ent = gCombatP->current_Ent;
  ent->TakePotion(choice->varU16,choice->varU8);
  gGlobals.combatBytes[0] = CombatState_9;
  Targets_MenuWeaponMarker(gCombatP->substruct2,ent);
  return NULL;
}

// An item was chosen: cast its stored spell.
BaseWidget * CombatItems_ItemChosen(BaseWidget *w0,BaseWidget *choice){
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  chara->spellSwitch = choice->varU16;
  chara->currSpell = choice->varU8;
  StartCasting();
  return NULL;
}


// Builds the menu: usable potions, then items with charges, with scroll
// arrows; selects this character's last choice.
WidgetCombatItems::WidgetCombatItems(s32 showWeapon,s32 showShield,s32 ShowArmor,u8 *gear,s32 *potions):
WidgetChoiceDia(32,120,gExpPakFlag?95:55,0,0){
  Color32 potionCol;
  STACK_PAD(potionCol);
  u16 wMax = 120;
  u32 i = 0;
  CombatEntity *ent = gCombatP->current_Ent;
  CharSheet *chara = ent->charSheetP;
  Color32 *c = &potionCol;
  c->R = 0;
  c->G = 200;
  c->B = 0;
  c->A = 0xe1;
  // load and free the potion icon just to get the icon size
  Borg8Header *icon = loadBorg8(BORG8_IconItemPotion);
  u16 iconSize = (icon->dat).Width;
  borg8_free(icon);
  for (i = 0; i < MAXPOTIONS; i++) {
    s32 slot = potions[i];
    if (slot != -1) {
      WidgetGroup *w = char_func_icon(potion_names[i],CombatItems_PotionChosen,i + (DB_POTION << 8),(u8)slot,
                                      &potionCol,BORG8_IconItemPotion,iconSize);
      wMax = MaxWidgetWidth(w,wMax);
      AppendScrollMenu(w);
    }
  }
  if (showWeapon) wMax = AddItem(&chara->weapons->base,CombatItems_ItemChosen,4,0,wMax,iconSize);
  if (showShield) wMax = AddItem(&chara->armor[1]->base,CombatItems_ItemChosen,3,0,wMax,iconSize);
  if (ShowArmor) wMax = AddItem(&chara->armor[0]->base,CombatItems_ItemChosen,2,0,wMax,iconSize);
  for (i = 0; i < GEARTOTAL; i++) {
    if (gear[i] != 0) wMax = AddItem(&chara->pItemList->pItem[i]->base,CombatItems_ItemChosen,5,(u8)i,wMax,iconSize);
  }
  Utilities::SetArrayVSpace(this->scrollMenu,3);
  Update();
  int member = find_char_in_party(chara);
  WidgetBorg8* up = WidgetB8(BORG8_ScrollBarArrowUp);
  WidgetBorg8* down = WidgetB8(BORG8_ScrollBarArrowDown);
  up->SetCoords(this->scrollMenu->posX - 8,(this->scrollMenu->posY - up->GetHeight()) - 2);
  down->SetCoords(this->scrollMenu->posX - 8,this->scrollMenu->boundY1 + 2);
  this->arrows = new WidgetScrollArrows(this->scrollMenu,up,down,0);
  this->arrows->SetColor(COLOR_WHITE);
  this->scrollMenu->Link(this->arrows);
  s8 sel = gCombatItemSelections[member];
  if (sel != -1) {
    WSMSub* s = (WSMSub*)this->scrollMenu->substruct;
    int last = s->numChoices - 1;
    sel = (last < sel) ? last : sel;
    s->highlight = sel;
    this->scrollMenu->Tick();
    s->yOff = s->yTarget;
  }
}




// Runs the chosen entry, remembers the choice for this character, frees the arrows.
WidgetCombatItems::~WidgetCombatItems(){
  Utilities::GetHighlightedEntry(this->scrollMenu)->AFunc();
  gCombatItemSelections[find_char_in_party(gCombatP->current_Ent->charSheetP)] = (u8)((WSMSub*)this->scrollMenu->substruct)->highlight;
  this->varU8 = 0;
  this->scrollMenu->Unlink(this->arrows);
  FREEQW(this->arrows);
}

// A and B do nothing themselves (the entries handle A).
BaseWidget* WidgetCombatItems::AFunc(){return NULL;}
BaseWidget* WidgetCombatItems::BFunc(){return NULL;}


// Adds an item with spell charges left as an entry (its spell's name and the
// item's image). Returns the new widest entry width.
u16 WidgetCombatItems::AddItem(ItemInstance *item,BaseWidget::buttonFunc UseFunc,u16 slotType,u8 slot,u16 wMax,u16 iconSize){
  Color32 col;
  STACK_PAD(col);
  u32 image;
  SpellCharges *charges;
  SpellInstance *spell;
  if ((item != NULL) && (charges = item->spellCharge, charges != NULL) &&
      (charges->Charges != 0) && (spell = charges->Spell, spell != NULL)) {
    image = 0;
    GetItemImage(item->id,&image);
    Color32 *c = &col;
    c->R = 200;
    c->G = 200;
    c->B = 0;
    c->A = 0xe1;
    WidgetGroup *w = char_func_icon((spell->base).name,UseFunc,slotType,slot,c,image,iconSize);
    wMax = MaxWidgetWidth(w,wMax);
    AppendScrollMenu(w);
  }
  return wMax;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_ui_CombatItems.inc"
