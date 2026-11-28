// =============================================================================
// Combat: the battle screen's portraits and radar
//
// During a battle, everyone fighting has a small portrait at the screen edge:
// the party on the right, the enemies on the left. These places are the
// "radar blips". Each portrait shows a health bar, its blip frame is coloured
// to show allies and possible targets, and crossbones are drawn over the
// fallen. When the battle starts, the portraits slide from the screen centre
// to their blips (GuiAnimationManager animators). This file also starts and
// frees the combat text box.
//
// Parts: combat_gui_init / combatgui_free (whole GUI), combatgui_frame (each
// frame), init_combatgui_struct (an entity joins the fight), the crossbone
// functions (an entity falls or flees), the blip colours and the health bars.
//
// Used by: the combat loop (combat_gui_init, combatgui_frame each frame,
// combatgui_free) and the combat code (init_combatgui_struct when an entity
// joins, the crossbone functions when one falls or flees).
//
// The globals below belong to this file but stay in the data block for now.
//
// ROM: 0x866B0-0x88080 (Rev 1); yaml name "combat/gui"
// Status: all 25 functions match.
// =============================================================================
// BUILD: combat/gui 866b0

#include "globals.h"
#include "combat/CombatStruct.h"
#include "combat/CombatGui.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "port/picture.h"   // PORT (stage H5): the side scope
#include "ui/widgets/CombatRadar.h"
#include "port/battle_info.h"   // PORT (N6): the stamina slice
#include "gameclasses/CharStats.h"
#include "port/turn_order.h"   // PORT (U76): TURN ORDER's portraits take the side portraits' place

#define FILENAME "./src/combatgui.cpp"

// Borg8 images of the radar blip frames (no names in Borgindecies.h yet).
#define BORG8_RADAR_BLIP_BIG   0x1C6
#define BORG8_RADAR_BLIP_SMALL 0x1C7

#define MAX_ENEMIES      12   // EncounterDat::enemy_entities
#define SUMMON_PLACES    2    // free portraits kept for summoned allies
#define NO_INDEX         0xFF // no blip or no combat entity
#define SLIDE_TIME       60   // frames for a portrait to reach its blip

// The GUI's widget menu (the shared popup widget, gPopupWidget in globals.h).
#define gCombatGuiMenu gPopupWidget

u8 gCombatPortraitCount;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D84)
CombatPortrait* gCombatPortraits;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D88)
CombatRadarBlip* gCombatRadarBlips;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D8C)
GuiAnimationManager* combat_gui_substruct;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D90)
u32 combat_gui_flag;  // PORT: was extern (N64 data block). initial values from ROM 0xE3D94, filled at start-up (port/data_image.h)
static u16 sPortBlipCount = 0;   // PORT (U76): the blips made (combat_gui_init_2), for TURN ORDER's hiding
u8 combat_gui_incrementer;  // PORT: was extern (N64 data block). zero in the ROM too (0xE3D98)

// Move the byte *p from its value now to <target> in <speed> frames.
inline GuiAnimatorCB::GuiAnimatorCB(u8* p, f32 target, f32 speed) {
    spd = speed;
    value = p;
    start = *p;
    goal = target;
}

// The same, for draw_crossbone. Written this way to match the original (last resort, no code):
// the start byte is pinned to $a2; the unused int only picks this overload.
inline GuiAnimatorCB::GuiAnimatorCB(u8* p, f32 target, f32 speed, int) {
    spd = speed;
    value = p;
    int initial = *p;
    start = initial;
    goal = target;
}

// Combat entity number i (combatEnts is really the first of an array of
// entity pointers).
static inline CombatEntity* CombatEnt(u32 i) {
    CombatEntity** ents = gCombatP->combatEnts;
    return ents[i];
}

// Builds the battle GUI: the radar widget, one portrait per party member,
// two free places for summons, one per enemy, the combat text box and the
// animation manager.
void combat_gui_init(void){
  u16 enemies = 0;
  u8 i;
  EncounterDat *enc = gCombatP->encounter_dat;
  combat_gui_incrementer = 0;
  Party *party = PARTY;
  gCombatGuiMenu = new WidgetMenu();
  WHANDLE->AddWidget(gCombatGuiMenu);
  gCombatGuiMenu->Link(new WidgetCombatRadar());
  gCombatPortraitCount = party->PartySize + SUMMON_PLACES;
  for (i = 0; i < MAX_ENEMIES; i++) {
    if (enc->enemy_entities[i]) {
      enemies++;
      gCombatPortraitCount++;
    }
  }
  ALLOCS(gCombatPortraits,gCombatPortraitCount * sizeof(CombatPortrait),236);
  combat_gui_init_2(gCombatGuiMenu,enemies,party->PartySize);
  N64memset(gCombatPortraits,0,gCombatPortraitCount * sizeof(CombatPortrait));
  for (i = 0; i < MAXPARTY; i++) {
    ItemID id;
    if ((party->Members[i]) && (id = party->Members[i]->ID, id != 0)) {
      make_combat_portrait(gCombatPortraits + combat_gui_incrementer,id,combat_gui_incrementer,1);
      combat_gui_incrementer++;
    }
  }
  for (i = 0; i < SUMMON_PLACES; i++) {
    make_combat_portrait(gCombatPortraits + combat_gui_incrementer,0,combat_gui_incrementer,1);
    gCombatPortraits[combat_gui_incrementer].state = PORTRAIT_FREE;
    combat_gui_incrementer++;
  }
  for (i = 0; i < MAX_ENEMIES; i++) {
    ItemID id = enc->enemy_entities[i];
    if (id) {
      make_combat_portrait(gCombatPortraits + combat_gui_incrementer,id,combat_gui_incrementer,0);
      combat_gui_incrementer++;
    }
  }
  CombatTextboxWidget_Init();
  gCombatGuiUnusedToggle = 1;
  combat_gui_substruct = new GuiAnimationManager(0x40);
  combat_gui_flag = 1;
}

// Frees everything combat_gui_init made.
void combatgui_free(void){
  if (combat_gui_substruct) {
    delete combat_gui_substruct;
    combat_gui_substruct = NULL;
  }
  CombatTextboxWidget_Free();
  for(u8 i=0;i<gCombatPortraitCount;i++){
      free_borg8_widget(gCombatPortraits[i].basePortait);
    }
  FREEPTR(gCombatPortraits,315);
  FREEPTR(gCombatRadarBlips,332);
  WHANDLE->FreeWidget(gCombatGuiMenu);
  FREEQW(gCombatGuiMenu);
  gCombatPortraitCount = 0;
  gCombatGuiMenu = NULL;
}

// Each frame: on the first one, sends the portraits to their radar places;
// then runs the animations and draws the GUI.
Gfx * combatgui_frame(Gfx *g,u8 delta){
  fadeFloatMirror = gGlobals.brightness;
  if (combat_gui_flag) {
    combat_gui_flag = 0;
    place_portraits_on_blips();
  }
  combatgui_tick_animations(delta);
  return combatgui_render(g,delta);
}


// An entity enters the battle (isEnemy: on the enemies' side): marks its
// portrait active (a newcomer takes a summon place and gets its portrait
// image) and moves it to a free radar blip; with no free blip, an enemy takes
// the blip of one that is gone.
void init_combatgui_struct(ItemID id,u8 entIndex,int isEnemy){
  CombatPortrait *p = NULL;
  u8 i;
  u8 blip;
  for (i = 0; i < gCombatPortraitCount; i++) {
    CombatPortrait *q = &gCombatPortraits[i];
    if ((q->state == PORTRAIT_WAITING) && (q->Owner == id)) {
      p = q;
      break;
    }
  }
  if (p == NULL) {
    // a newcomer (a summon): take a free place
    i = 0;
    for (; i < gCombatPortraitCount && (p = &gCombatPortraits[i])->state != PORTRAIT_FREE; i++) {}   // (p ends on the first free one)
    p->basePortait->borg8 = loadBorg8(gEntityDB->GetPortrait(id));
    if (isEnemy) p->state = PORTRAIT_ENEMY;
    else {
      COMPILER_BARRIER();   // (keeps this a real if/else with a jump, as in the ROM)
      p->state = PORTRAIT_PARTY;
    }
    p->cEntIndex = entIndex;
    for (i = 0; i < gCombatPortraitCount; i++) {
      if (gCombatRadarBlips[i].forSummon) {
        blip = i;
        goto haveBlip;
      }
    }
  }
  if (!isEnemy) p->state = PORTRAIT_PARTY;
  else p->state = PORTRAIT_ENEMY;
  p->cEntIndex = entIndex;
  blip = get_combat_gui_index_(isEnemy);
  CombatPortrait *q;
  if (blip != NO_INDEX) goto haveBlip;
  if (!isEnemy) return;
  // no free blip: find an enemy that is gone (q)
  // written this way to match the original: the search is spelled out with gotos (portrait 0
  // first, then the shared move below, then the rest as a goto loop), which gives the ROM's
  // block order and keeps the count and table loads inside the loop
  i = 0;
  q = NULL;
  if (gCombatPortraitCount == 0) goto foundGone;
  {
    CombatPortrait *r = &gCombatPortraits[0];
    if (r->state != PORTRAIT_ENEMY_GONE) goto scanMoreGone;
    q = r;
    goto foundGone;
  }
 haveBlip:
  move_portrait_to_blip(blip,p);
  return;
 scanMoreGone:
  if (++i < gCombatPortraitCount) {
    CombatPortrait *r = &gCombatPortraits[i];
    if (r->state != PORTRAIT_ENEMY_GONE) goto scanMoreGone;
    q = r;
  }
 foundGone:
  // swap blips with it
  if (q) {
    q->state = PORTRAIT_GONE;
    u8 qBlip = q->blipIndex;
    move_portrait_to_blip(p->blipIndex,q);
    move_portrait_to_blip(qBlip,p);
  }
}

// Crossbones over the portrait of combat entity entIndex (it fell).
void pass_to_draw_crossbones(ItemID id,char entIndex){
  draw_crossbones_2(id,entIndex,BORG8_PortraitCrossbone,0);
}

// The same for an entity that fled.
void flee_draw_crossbones(ItemID id,char entIndex){
  draw_crossbones_2(id,entIndex,BORG8_PortraitCrossbone,1);
}


// Puts overlay image borgId over the active portrait of entity entIndex and
// marks it gone (enemies: PORTRAIT_ENEMY_GONE, remembering whether it fled).
void draw_crossbones_2(ItemID id,char entIndex,u32 borgId,int fled){
  CombatPortrait *p = NULL;
  for (u8 i = 0; i < gCombatPortraitCount; i++) {
    CombatPortrait *q = &gCombatPortraits[i];
    if (q->cEntIndex == entIndex) {
      u8 state = q->state;
      // only portraits in the fight (party or enemy); written this way to match the
      // original: one test per state (with || GCC merges them differently)
      if (state == PORTRAIT_WAITING) continue;
      if (state == PORTRAIT_GONE) continue;
      if (state == PORTRAIT_ENEMY_GONE) continue;
      if (state == PORTRAIT_FREE) continue;
      p = q;
      break;
    }
  }
  draw_crossbone(p,borgId);
  if (p->state != PORTRAIT_ENEMY) p->state = PORTRAIT_GONE;
  else {
    p->state = PORTRAIT_ENEMY_GONE;
    p->fled = fled;
  }
}

// Crossbones over the portrait of a party member that starts the battle dead.
void draw_dead_crossbones(ItemID id){
  for(u32 i=0;i<gCombatPortraitCount;i++){
      CombatPortrait *p = &gCombatPortraits[i];
      if ((p->state == PORTRAIT_WAITING) && (p->Owner == id)) {
        p->state = PORTRAIT_GONE;
        p->fled = 1;
        draw_crossbone(p,BORG8_PortraitCrossbone);
        return;
      }
  }
}

// Runs the GUI animations.
void combatgui_tick_animations(u8 delta){combat_gui_substruct->Tick(delta);}

// Draws the GUI: radar colours, text box, widgets, health bars.
Gfx * combatgui_render(Gfx *g,u8 delta){
  RSPFUNC6(g);
  three_combat_gui_funcs(delta);
  g = CombatTextboxWidget_Tick(g,delta);
  // PORT (U76, Jeremy 2026-11-28: "new row replace them"): with TURN ORDER on the portraits at the sides, their blips
  // and health bars are not drawn (only hidden for the frame: they keep moving and changing as the game has them)
  if (Port_TurnOrderHidesSides()) {
    u32 keepP[64], keepO[64], keepB[64];
    u16 np = gCombatPortraitCount < 64 ? gCombatPortraitCount : 64;
    for (u16 i = 0; i < np; i++) {
      CombatPortrait *p = &gCombatPortraits[i];
      keepP[i] = p->basePortait ? p->basePortait->visible : 0;
      keepO[i] = p->Overlay ? p->Overlay->visible : 0;
      keepB[i] = 0;
      if (p->basePortait) p->basePortait->visible = 0;
      if (p->Overlay) p->Overlay->visible = 0;
    }
    u16 nb = 0;
    for (; gCombatRadarBlips && nb < 64 && nb < sPortBlipCount; nb++) {
      CombatRadarBlip *b = &gCombatRadarBlips[nb];
      keepB[nb] = b->widget ? b->widget->visible : 0;
      if (b->widget) b->widget->visible = 0;
    }
    g = tick_and_render_widgets(g);
    for (u16 i = 0; i < np; i++) {
      CombatPortrait *p = &gCombatPortraits[i];
      if (p->basePortait) p->basePortait->visible = keepP[i];
      if (p->Overlay) p->Overlay->visible = keepO[i];
    }
    for (u16 i = 0; i < nb; i++)
      if (gCombatRadarBlips[i].widget) gCombatRadarBlips[i].widget->visible = keepB[i];
    return g;
  }
  g = tick_and_render_widgets(g);
  return CombatDrawHealthbar(g,delta);
}

// Sets up one portrait (image of `id`, or none) in the screen centre.
void make_combat_portrait(CombatPortrait *portrait,ItemID id,u8 count,u32 isParty){
  Borg8Header *img;

  img = NULL;
  if (id) img = loadBorg8(gEntityDB->GetPortrait(id));
  WidgetBorg8Combat *widget = ConstructWidgetBorg8Combat(gCombatGuiMenu,img,SCREEN_CENTERW,SCREEN_CENTERH,1);
  portrait->isParty = isParty;
  portrait->basePortait = widget;
  portrait->Owner = id;
  portrait->cEntIndex = NO_INDEX;
  portrait->blipIndex = NO_INDEX;
}


// Makes the radar blips: the party and two summon places on the right, the
// enemies on the left: four big ones, then small ones in up to two columns.
void combat_gui_init_2(BaseWidget *parent,u8 enemies,u8 partySize){
  u16 y = 18;
  u16 n = 0;
  u8 i;
  u32 size = (u8)(enemies + partySize + SUMMON_PLACES) * sizeof(CombatRadarBlip);
  ALLOCS(gCombatRadarBlips,size,652);
  sPortBlipCount = (u8)(enemies + partySize + SUMMON_PLACES);   // PORT (U76)
  N64memset(gCombatRadarBlips,0,size);
  // the party, right side
  for (i = 0; i < partySize; i++) {
    draw_radar_blip(n++,parent,270,y,2,BORG8_RADAR_BLIP_BIG,23,23,0,2,1);
    y += 28;
  }
  // two free places (summons), right side
  for (i = 0; i < SUMMON_PLACES; i++) {
    draw_radar_blip(n++,parent,270,y,2,BORG8_RADAR_BLIP_BIG,23,23,0,2,0);
    y += 28;
    gCombatRadarBlips[n - 1].forSummon = 1;
  }
  // up to 4 big enemy portraits, left side
  y = 18;
  for (i = 0; (i < enemies) && (i < 4); i++) {
    draw_radar_blip(n++,parent,21,y,2,BORG8_RADAR_BLIP_BIG,23,23,1,0,1);
    y += 28;
  }
  // the rest small, in up to two columns of 4
  u16 rest = enemies - i;
  u16 y2 = y;
  for (i = 0; (i < rest) && (i < 4); i++) {
    draw_radar_blip(n++,parent,21,y,1,BORG8_RADAR_BLIP_SMALL,11,10,1,0,1);
    y += 12;
  }
  y = y2;
  for (; i < rest; i++) {
    draw_radar_blip(n++,parent,35,y,1,BORG8_RADAR_BLIP_SMALL,11,10,1,0,1);
    y += 12;
  }
}

// Sets up radar blip `index`: its frame image at (x,y) and where a portrait
// placed on it goes.
void draw_radar_blip(u16 index,BaseWidget *parent,u16 x,u16 y,u16 pad,u32 borg8,u16 w,u16 h,
                     u32 side,u16 xoff,u32 visible){
  CombatRadarBlip *blip = gCombatRadarBlips + index;
  // PORT: blip->isFree = 1. The original wrote it as word 3 of the blip (to match the ROM's instruction order), which
  // is isFree in the N64 layout (a 4-byte widget pointer); on PC the pointer is 8 bytes and word 3 is width/height, so
  // no blip was ever free and the first combat crashed placing a portrait on blip NO_INDEX (A5 G6).
  blip->isFree = 1;
  blip->x = xoff + (x + pad);
  blip->y = y + pad;
  blip->width = w;
  blip->height = h;
  blip->side = side;
  blip->forSummon = 0;
  blip->widget = ConstructWidgetBorg8Combat(parent,loadBorg8(borg8),x,y,visible);
}

// A new WidgetBorg8Combat at (x,y), linked to parent if given.
WidgetBorg8Combat *
ConstructWidgetBorg8Combat(BaseWidget *parent,Borg8Header *img,u16 x,u16 y,u32 visible){
  WidgetBorg8Combat *w = new WidgetBorg8Combat(img,visible);
  if (w == NULL) return NULL;
  w->SetCoords(x,y);
  if (parent) parent->Link(w);
  return w;
}

// The first free radar blip on `side` (0 party, 1 enemies), or NO_INDEX.
u8 get_combat_gui_index_(int side){
  for(u8 i=0;i<gCombatPortraitCount;i++){
    CombatRadarBlip *b = &gCombatRadarBlips[i];
    if ((b->side == side) && (b->isFree) && (!b->forSummon)) return i;
  }
  return NO_INDEX;
}

// Moves a portrait (and its overlay) to radar blip blipIndex with animations.
void move_portrait_to_blip(u8 blipIndex,CombatPortrait *portrait){
  CombatRadarBlip *blip = gCombatRadarBlips + blipIndex;
  blip->isFree = 0;
  portrait->blipIndex = blipIndex;
  blip->widget->visible = 1;
  // PORT: blip->forSummon = 0 (the original wrote word 5 of the blip, forSummon in the N64 layout; on PC it is `side`,
  // see draw_radar_blip)
  blip->forSummon = 0;

  combat_gui_substruct->AddItem(new GuiAnimatorBlip(&portrait->basePortait->posX,&blip->x,SLIDE_TIME));
  combat_gui_substruct->AddItem(new GuiAnimatorS16(&portrait->basePortait->posY,blip->y,SLIDE_TIME,&double_array_1));
  combat_gui_substruct->AddItem(new GuiAnimatorU16(&portrait->basePortait->width,(u16 *)&blip->width,SLIDE_TIME,&double_array_0));
  combat_gui_substruct->AddItem(new GuiAnimatorU16(&portrait->basePortait->height,(u16 *)&blip->height,SLIDE_TIME,&double_array_0));
  if (portrait->Overlay) {
    combat_gui_substruct->AddItem(new GuiAnimatorBlip(&portrait->Overlay->posX,&blip->x,SLIDE_TIME));
    combat_gui_substruct->AddItem(new GuiAnimatorS16(&portrait->Overlay->posY,blip->y,SLIDE_TIME,&double_array_1));
    combat_gui_substruct->AddItem(new GuiAnimatorU16(&portrait->Overlay->width,(u16 *)&blip->width,SLIDE_TIME,&double_array_0));
    combat_gui_substruct->AddItem(new GuiAnimatorU16(&portrait->Overlay->height,(u16 *)&blip->height,SLIDE_TIME,&double_array_0));
  }
}


// Sends every portrait without a blip to a free one on its side.
void place_portraits_on_blips(void){
  for(u16 i=0;i<gCombatPortraitCount;i++){
      CombatPortrait *p = &gCombatPortraits[i];
      if ((p->blipIndex == NO_INDEX) && (p->state != PORTRAIT_FREE)) {
        p->blipIndex = get_combat_gui_index_(p->isParty ^ 1);
        move_portrait_to_blip(p->blipIndex,p);
      }
  }
}

// All radar blips back to their normal colour.
void reset_blip_colors(void){
    for(u32 i=0;i<gCombatPortraitCount;i++){
        CombatRadarBlip *b = &gCombatRadarBlips[i];
        b->widget->SetColor(0,0,0,200);
    }
}

// Gold frame for the blips of entities that fled.
void color_fled_blips(void){
    for(u32 i=0;i<gCombatPortraitCount;i++){
        CombatPortrait *p = &gCombatPortraits[i];
        if ((p->fled) && (p->blipIndex != NO_INDEX))
          gCombatRadarBlips[p->blipIndex].widget->SetColor(200,164,0,255);
    }
}

// Colours the blips of active entities: allies gold, attack targets green,
// spell targets red, the chosen target bright.
void color_active_blips(void){
  for(u8 i=0;i<gCombatPortraitCount;i++){
      CombatPortrait *p = &gCombatPortraits[i];
      u8 state = p->state;
      // only portraits in the fight (party or enemy); written this way to match the
      // original: one test per state (with || GCC merges them differently)
      if (state == PORTRAIT_WAITING) continue;
      if (state == PORTRAIT_GONE) continue;
      if (state == PORTRAIT_ENEMY_GONE) continue;
      if (state == PORTRAIT_FREE) continue;
      if (p->blipIndex != NO_INDEX) {
        WidgetBorg8Combat *frame = gCombatRadarBlips[p->blipIndex].widget;
        if (CombatEnt(p->cEntIndex)){
          CombatAIInfo *ai = CombatEnt(p->cEntIndex)->aiP;
          if (ai) {
            if (CombatAI::IsAlly(ai)) frame->SetColor(200,164,0,0xff);
          }
        }
        // [0]: weapon attack targets, [1]: spell targets
        if (gCombatP->substruct2[0].canTarget[p->cEntIndex])
          frame->SetColor(0,200,0,0x96);
        if (gCombatP->substruct2[1].canTarget[p->cEntIndex])
          frame->SetColor(200,0,0,0x96);
        if ((gCombatP->substruct2[0].chosen[p->cEntIndex]) &&
           (gCombatP->substruct2[0].canTarget[p->cEntIndex])){
          if ((gGlobals.combatBytes[0] == CombatState_9) || (gGlobals.combatBytes[0] == CombatState_18)) {
            frame->SetColor(COLOR_GREEN0);
          }
        }
        if (((gCombatP->substruct2[1].chosen[p->cEntIndex]) &&
            (gCombatP->substruct2[1].canTarget[p->cEntIndex])) &&
            ((u32)(gGlobals.combatBytes[0] - CombatState_10) < 2)) {
          frame->SetColor(0xff,0,0,0xff);
        }
      }
  }
}

// Recolours all radar blips.
void three_combat_gui_funcs(u8 delta){
  reset_blip_colors();
  color_fled_blips();
  color_active_blips();
}


// Draws a health bar beside each active portrait (party on the left of it,
// enemies on the right), in the colour for the HP left.
Gfx * CombatDrawHealthbar(Gfx *g,u32 delta){
  s16 xOffsets[2] = {-4,24};
  STACK_PAD(xOffsets);
  Color32 hpColBlended;
  STACK_PAD(hpColBlended);
  for (u16 i = 0; i < gCombatPortraitCount; i++) {
    CombatPortrait *p = &gCombatPortraits[i];
    u8 state = p->state;
    // only portraits in the fight (party or enemy); written this way to match the
    // original: one test per state (with || GCC merges them differently)
    if (state == PORTRAIT_WAITING) continue;
    if (state == PORTRAIT_GONE) continue;
    if (state == PORTRAIT_ENEMY_GONE) continue;
    if (state == PORTRAIT_FREE) continue;
    CharSheet *chara = CombatEnt(p->cEntIndex)->charSheetP;
    Color32 hpCol = getHPColor(chara);
    STACK_PAD(hpCol);
    Portraits::BlendColors(&hpCol,&hpColBlended,gGlobals.brightness);
    u8 side = p->state != PORTRAIT_PARTY;
    CombatRadarBlip *blip = &gCombatRadarBlips[p->blipIndex];
    u16 x = blip->x + xOffsets[side];
    float frac = (float)Entity::getHPCurrent(chara) / (float)Entity::getHPMax(chara);
    if (1.0f < frac) frac = 1.0f;
    u16 top = (u16)(blip->y + blip->height) - (u32)((u16)blip->height * frac);
    u16 x1 = x + 3;
    u16 bottom = blip->y + blip->height;
    if (top == bottom) top--;
    Port_PictureSideScope portSide(side ? -1.0f : 1.0f);   // PORT (stage H5): with the portraits, at the window's sides when wide
    g = DrawRectangle(g,x,blip->y,x1,bottom,0,0,0,0xff);
    g = DrawRectangle(g,x,top,x1,bottom,hpColBlended.R,hpColBlended.G,hpColBlended.B,0xff);
    if (Port_BattleInfoOn()) {   // PORT (N6): the stamina, the first-lost slice at the top of the bar, in its own colour
      float stamFrac = (float)CharStats::getModded(chara->Stats, STAT_STAM) / (float)Entity::getHPMax(chara);
      if (stamFrac > frac) stamFrac = frac;
      u16 stamBottom = top + (u16)((u16)blip->height * stamFrac);
      if (stamBottom > top) {
        Color32 stamCol, stamBlended;
        Port_BattleInfoStaminaColor(&stamCol);
        Portraits::BlendColors(&stamCol,&stamBlended,gGlobals.brightness);
        g = DrawRectangle(g,x,top,x1,stamBottom,stamBlended.R,stamBlended.G,stamBlended.B,0xff);
      }
    }

  }
  return g;
}

// Puts image borgId over a portrait and fades it in.
void draw_crossbone(CombatPortrait *portrait,u32 borgId){
  portrait->Overlay = ConstructWidgetBorg8Combat(portrait->basePortait,loadBorg8(borgId),portrait->basePortait->posX,portrait->basePortait->posY,1);
  portrait->Overlay->SetWidth(portrait->basePortait->GetWidth());
  portrait->Overlay->SetHeight(portrait->basePortait->GetHeight());
  portrait->Overlay->col.A = 0;
  // written this way to match the original: the overload that pins the start byte (GuiAnimation.h)
  combat_gui_substruct->AddItem(new GuiAnimatorCB(&portrait->Overlay->col.A,255,60.0,0));
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/combat_ui_Gui.inc"
