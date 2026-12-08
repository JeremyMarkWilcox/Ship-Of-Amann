// =============================================================================
// Widget: the combat skills menu (C-Down)
//
// The scroll menu that opens with C-Down in a battle: the character's battle
// skills (lay on hands, heal with herbs, troubadour song) and the spells it
// can cast now, sorted by name, each with its icon. Choosing one starts the
// action; the menu remembers the last choice per party member.
//
// Used by: combat/skillValues (combat_menu_C_down).
//
// The global gCombatSkillSelections belongs to this file but stays in the
// data block for now.
//
// ROM: 0x891E0-0x89BA0 (Rev 1); yaml name "widget/CombatSkills"
// BUILD: widget/CombatSkills 891e0   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "ui/widgets/CombatScrollMenu.h"
#include "combat/CombatStruct.h"
#include "lib/quicksort.h"

s8 gCombatSkillSelections[16];  // PORT: was extern (N64 data block). initial values from ROM 0xE3DC0, filled at start-up (port/data_image.h) (size from the N64 layout)

#include "port/battle_info.h"   // PORT (N6): the costs in the entries
#include "port/port_log.h"   // PORT (U103)
#include <cstdio>

// Opens the skills menu.
WidgetCombatSkills* InitCombatSkillsMenu(u8 *spells,s32 troub,s32 hands,s32 herbs){
    return new WidgetCombatSkills(spells,troub,hands,herbs);
}

// One menu entry: an icon (if any) and a text, in colour col; choosing it
// calls AFunc. index8/index16 are stored in the entry for AFunc.
WidgetGroup *
char_func_icon(const char* str,BaseWidget::buttonFunc AFunc,u16 index16,u8 index8,Color32 *col,u32 borg8,u16 height){
  WidgetGroup *wg = new WidgetGroup(2);
  if (borg8) {
    Borg8Header *img = loadBorg8(borg8);
    wg->AddToGroup(new WidgetBorg8(img),0,0,false);
  }
  WidgetText* wt = WTextSafe(str);
  wg->AddToGroup(wt,height + 5,(height >> 1) - (s16)(wt->GetHeight() >> 1),true);
  wg->SetColor(col->R,col->G,col->B,col->A);
  wg->AButtonFunc = AFunc;
  wg->varU16 = index16;
  wg->varU8 = index8;
  return wg;
}

// The larger of wMax and the widget's width.
u16 MaxWidgetWidth(BaseWidget *w,u16 wMax){
  return (wMax <= w->GetWidth()) ? w->GetWidth() : wMax;
}

// The party slot (0-3) of a character, or -1.
int find_char_in_party(CharSheet *chara){
  if (chara == NULL) return -1;
  for (u32 i = 0; i < 4; i++) {
    if (PARTY->Members[i] == chara) return i;
  }
  return -1;
}

// Forgets the last choice of every party member (start of a battle).
void init_combatSkillValues(void){
  for(u32 i=0;i<4;i++){gCombatSkillSelections[i]=-1;}
}

// A spell was chosen: makes it the current spell and starts aiming it.
BaseWidget * CombatSkills_SpellChosen(BaseWidget *w0,BaseWidget *choice){
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  if (chara->spellbook->spells[choice->varU8] == NULL) return NULL;
  chara->spellSwitch = 1;
  chara->currSpell = choice->varU8;
  StartCasting();
  return NULL;
}

// "Perform" was chosen: the troubadour song (state 25).
BaseWidget * Troubador_perform(BaseWidget *w0,BaseWidget *w1){
  gGlobals.combatBytes[0] = CombatState_25;
  Targets_Start(gCombatP->substruct2,gCombatP->current_Ent);
  return NULL;
}

// "Lay On Hands" was chosen: pick a target to heal.
BaseWidget * combat_layOnHands(BaseWidget *w0,BaseWidget *w1){
  CombatEntity *ent = gCombatP->current_Ent;
  ent->UnsetFlag(COMBATENT_MEDIC);
  ent->UnsetFlag(COMBATENT_HERBS);
  ent->ChooseLayOnHands();
  gGlobals.combatBytes[0] = CombatState_9;
  Targets_MenuWeapon(gCombatP->substruct2,ent);
  return NULL;
}

// "Heal With Herbs" was chosen: pick a target to heal.
BaseWidget * combat_healWithHerbs(BaseWidget *w0,BaseWidget *w1){
  CombatEntity *ent = gCombatP->current_Ent;
  ent->UnsetFlag(COMBATENT_MEDIC);
  ent->UnsetFlag(COMBATENT_HERBS);
  ent->ChooseHerbs();
  gGlobals.combatBytes[0] = CombatState_9;
  Targets_MenuWeapon(gCombatP->substruct2,ent);
  return NULL;
}

// Quicksort compare: spells by name.
int CombatSortItemsByName(CombatMenuSpell *a,CombatMenuSpell *b){
  return N64strcmp((a->spellP->base).name,(b->spellP->base).name);
}

// Lists the usable spells of the spell book in out. Returns how many.
int GetUsableSpells(u8 *usable,CombatMenuSpell *out,CharSheet *chara){
  SpellBook *book = chara->spellbook;
  u16 i = 0;
  int count = 0;
  if (book->count != 0) {
    do {
      SpellInstance *sp;
      if ((usable[i] != 0) && (sp = book->spells[i], sp != NULL)) {
        out->index = i;
        out->spellP = sp;
        out++;
        count++;
      }
      i++;
    } while (i < book->count);
  }
  return count;
}

// Builds the menu: the skills, then the usable spells sorted by name, with
// scroll arrows; selects this character's last choice.
WidgetCombatSkills::WidgetCombatSkills(u8 *spells,s32 troub,s32 hands,s32 herbs):
WidgetChoiceDia(62,Port_BattleInfoOn()?220:120,gExpPakFlag?95:55,0,0){   // PORT (N6): wider for the costs
  Color32 skillCol;
  STACK_PAD(skillCol);
  Color32 spellCol;
  STACK_PAD(spellCol);
  CombatMenuSpell list[64];
  u32 schoolIcon;
  CharSheet *chara;
  WidgetGroup *w;
  u16 wMax = 120;
  chara = gCombatP->current_Ent->charSheetP;
  Color32 *c = &skillCol;
  c->R = 0;
  c->G = 0x80;
  c->B = 0xe1;
  c->A = 0xe1;
  spellCol.R = 0xe1;
  spellCol.G = 0x50;
  spellCol.B = 0x50;
  spellCol.A = 0xe1;
  // load and free a skill icon just to get the icon size
  Borg8Header *icon = loadBorg8(BORG8_IconSkTroubador);
  u16 iconSize = (icon->dat).Width;
  borg8_free(icon);
  // PORT (U103): with BATTLE INFO SHOWN each skill says its Stamina cost; one the member can't pay now is dimmed and
  // marked (varU16 1 / 2) so the closing menu refuses it (Port_CombatSkillsRefused) instead of starting it
  bool info = Port_BattleInfoOn();
  s32 stam = CharStats::getModded(chara->Stats,STAT_STAM);
  Color32 skillDim = { (u8)(skillCol.R >> 1), (u8)(skillCol.G >> 1), (u8)(skillCol.B >> 1), skillCol.A };
  char entry[64];
  if (hands) {
    if (info) {
      int cost = Port_BattleInfoHandsCost();
      Port_BattleInfoSkillEntry("Lay On Hands",cost,-1,entry,sizeof(entry));
      bool pay = cost <= stam;
      w = char_func_icon(entry,combat_layOnHands,pay ? 0 : 1,0,pay ? &skillCol : &skillDim,BORG8_IconSkHealer,iconSize);
    } else
    w = char_func_icon("Lay On Hands",combat_layOnHands,0,0,&skillCol,BORG8_IconSkHealer,iconSize);
    wMax = MaxWidgetWidth(w,120);
    AppendScrollMenu(w);
  }
  if (herbs) {
    if (info) {
      int cost = Port_BattleInfoHerbsCost(chara);
      int carried = Port_BattleInfoHerbsCarried();
      Port_BattleInfoSkillEntry("Heal With Herbs",cost,carried,entry,sizeof(entry));
      u16 refuse = carried <= 0 ? 2 : (cost <= stam ? 0 : 1);
      w = char_func_icon(entry,combat_healWithHerbs,refuse,0,refuse ? &skillDim : &skillCol,BORG8_IconSkHealer,iconSize);
    } else
    w = char_func_icon("Heal With Herbs",combat_healWithHerbs,0,0,&skillCol,BORG8_IconSkHealer,iconSize);
    wMax = MaxWidgetWidth(w,wMax);
    AppendScrollMenu(w);
  }
  if (troub) {
    if (info) {
      int cost = Port_BattleInfoSongCost();
      snprintf(entry,sizeof(entry),"Perform  %d ST, then 1 a round",cost);
      bool pay = cost <= stam;   // (as shipped a song started at 1 or 2 Stamina took the rest from Endurance)
      w = char_func_icon(entry,Troubador_perform,pay ? 0 : 1,0,pay ? &skillCol : &skillDim,BORG8_IconSkTroubador,iconSize);
    } else
    w = char_func_icon("Perform",Troubador_perform,0,0,&skillCol,BORG8_IconSkTroubador,iconSize);
    wMax = MaxWidgetWidth(w,wMax);
    AppendScrollMenu(w);
  }
  u32 count = GetUsableSpells(spells,list,chara);
  QSort(list,count,CombatSortItemsByName);
  schoolIcon = 0;
  for (u32 i = 0; i < count; i++) {
    SpellInstance *sp = list[i].spellP;
    if (sp) {
      getSchoolIcon(sp->school,&schoolIcon);
      if (Port_BattleInfoOn()) {   // PORT (N6): "Fireball  14 ST  spice x3", dimmed when the caster can't pay it now
        char entry[64];
        bool canPay = Port_BattleInfoEntry(chara,sp,entry,sizeof(entry));
        Color32 dim = { (u8)(spellCol.R >> 1), (u8)(spellCol.G >> 1), (u8)(spellCol.B >> 1), spellCol.A };
        // (U103) a spell it can't pay is refused when the menu closes: 1 the Stamina, 2 the ingredient
        u16 refuse = 0;
        if (!canPay) {
          int carried = 0;
          refuse = (Port_BattleInfoIngredient(sp,&carried) && carried <= 0) ? 2 : 1;
        }
        w = char_func_icon(entry,CombatSkills_SpellChosen,refuse,(u8)list[i].index,canPay ? &spellCol : &dim,schoolIcon,iconSize);
      } else
      w = char_func_icon((sp->base).name,CombatSkills_SpellChosen,0,(u8)list[i].index,&spellCol,schoolIcon,iconSize);
      wMax = MaxWidgetWidth(w,wMax);
      AppendScrollMenu(w);
    }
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
  s8 sel = gCombatSkillSelections[member];
  if (sel != -1) {
    WSMSub* s = (WSMSub*)this->scrollMenu->substruct;
    int last = s->numChoices - 1;
    sel = (last < sel) ? last : sel;
    s->highlight = sel;
    this->scrollMenu->Tick();
    s->yOff = s->yTarget;
  }
}






// PORT (U103): a dimmed entry (BATTLE INFO SHOWN: the member can't pay it now) isn't started: the battle box says why
// and the member still chooses an action (the closing menu has already gone back to combat state 1). As shipped a
// spell the caster couldn't pay was aimed and then failed.
static bool Port_CombatSkillsRefused(BaseWidget *entry){
  if (entry == NULL || entry->varU16 == 0 || !Port_BattleInfoOn()) return false;
  CharSheet *chara = gCombatP->current_Ent->charSheetP;
  SpellInstance *spell = NULL;
  if (entry->AButtonFunc == CombatSkills_SpellChosen && chara->spellbook) spell = chara->spellbook->spells[entry->varU8];
  char text[96];
  if (entry->varU16 == 2) {
    int carried = 0;
    const char *what = spell ? Port_BattleInfoIngredient(spell,&carried) : "herbs";
    snprintf(text,sizeof(text),"The party has no %s.",what ? what : "ingredient");
  } else {
    int cost = 0;
    if (spell) cost = Port_BattleInfoSpellCost(chara,spell);
    else if (entry->AButtonFunc == combat_healWithHerbs) cost = Port_BattleInfoHerbsCost(chara);
    else if (entry->AButtonFunc == combat_layOnHands) cost = Port_BattleInfoHandsCost();
    else cost = Port_BattleInfoSongCost();
    snprintf(text,sizeof(text),"%s is too tired (needs %d Stamina).",chara->name,cost);
  }
  copy_string_to_combat_textbox(gCombatP,text,0);
  print_combat_textbox(gCombatP,text,0);
  Port_Log("battle info: refused (%s): %s", entry->varU16 == 2 ? "ingredient" : "stamina", text);
  return true;
}

// Runs the chosen entry, remembers the choice for this character, frees the arrows.
WidgetCombatSkills::~WidgetCombatSkills(){
  BaseWidget *chosen = Utilities::GetHighlightedEntry(this->scrollMenu);
  if (!Port_CombatSkillsRefused(chosen)) chosen->AFunc();
  gCombatSkillSelections[find_char_in_party(gCombatP->current_Ent->charSheetP)] = (u8)((WSMSub*)this->scrollMenu->substruct)->highlight;
  this->varU8 = 0;
  this->scrollMenu->Unlink(this->arrows);
  FREEQW(this->arrows);
}

// A and B do nothing themselves (the entries handle A).
BaseWidget* WidgetCombatSkills::AFunc(){return NULL;}
BaseWidget* WidgetCombatSkills::BFunc(){return NULL;}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_ui_CombatSkills.inc"
