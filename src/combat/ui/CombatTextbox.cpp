// =============================================================================
// Widget: the combat text box
//
// The caption box at the bottom of the battle screen that tells what happens
// ("X attacks Y"), with the portrait of the character whose turn it is. It is a
// WidgetCinematicText with a portrait (and its highlight frame) added. Lock()
// freezes text and portrait (used at the end of a battle).
//
// Used by: the combat loop (Init/Free/Tick) and combat messages (SetText/Lock).
//
// ROM: 0x88390-0x88790 (Rev 1); yaml name "widget/CombatTextbox" (split from
// "combat/gui")
// BUILD: widget/CombatTextbox 88390   (yaml file name, ROM start: this file is finished and built into the ROM)
// =============================================================================

#include "globals.h"
#include "ui/widgets/WidgetCombatTextbox.h"
#include "port/enhance.h"   // PORT (N5)
#include "port/port_log.h"
#include "port/picture.h"   // PORT (B91, Q49)
#include "combat/CombatStruct.h"

// Creates the text box (once per battle).
void CombatTextboxWidget_Init(void){
  if (!gWidgetCombatTextboxP) {
    gWidgetCombatTextboxP = new WidgetCombatTextbox();
    gCombatTextboxSpeaker = 0;
  }
}

// Deletes the text box.
void CombatTextboxWidget_Free(void){
  if (gWidgetCombatTextboxP) {
    delete gWidgetCombatTextboxP;
    gWidgetCombatTextboxP = NULL;
    gCombatTextboxSpeaker = 0;
  }
}

// Each frame: shows the portrait of the character whose turn it is, runs the
// box's Tick once per elapsed frame and draws it.
Gfx * CombatTextboxWidget_Tick(Gfx *g,u8 delta){
  if (gWidgetCombatTextboxP == NULL) return g;
  CombatEntity *ent = gCombatP->current_Ent;
  if (ent == NULL) return g;
  CharSheet *chara = ent->charSheetP;
  if (chara == NULL) return g;
  if (chara->ID != gCombatTextboxSpeaker) {
    gCombatTextboxSpeaker = chara->ID;
    gWidgetCombatTextboxP->SetPortrait(gEntityDB->GetPortrait(gCombatTextboxSpeaker));
  }
  while (delta-- != 0) gWidgetCombatTextboxP->Tick();
  // PORT (B91, the art audit's pick 1): drawn inside its own side scope, so in a wide window its portrait and text sit
  // at the window's left edge, as stage H5 meant (a widget's portSide is applied only when its parent or the widget
  // handler draws it, and this box is drawn here directly). The band and its gradient stay stretched across the window
  // (src/borg/Image.cpp: bands aren't shifted).
  Port_PictureSideScope side(gWidgetCombatTextboxP->portSide);
  // PORT (Q49): in wide the text runs further right (see CombatTextbox_TextRight); in 4:3 the shift is 0: as shipped
  gWidgetCombatTextboxP->textW->boundX1 = CombatTextbox_TextRight(-Port_PictureSideShift());
  return gWidgetCombatTextboxP->Render(g,FULL_SCREENSPACE);
}

// Shows a message (unless locked).
void CombatTextboxWidget_SetText(char *txt){gWidgetCombatTextboxP->SetText(txt);}

// Shows the portrait of `id` and freezes the box.
void CombatTextboxWidget_Lock(ItemID id){
  gWidgetCombatTextboxP->SetPortrait(gEntityDB->GetPortrait(id));
  gWidgetCombatTextboxP->Lock();
}

// The box: text area (0,180)-(246,240) in off-white, plus the portrait frame
// and an empty portrait. (The ROM builds the area and the colour as stack
// temporaries before calling the base constructor; the GCC statement
// expressions ({ ... }) give the same code, 64-byte stack slots included.)
// PORT: the area and colour are file-scope copies with the same values (were GCC statement
// expressions whose locals were gone before the base constructor read them; it only reads them).
static u16 sCombatTextboxDims[4] = {0, 180, 246, 240};
static Color32 sCombatTextboxColor = {0xE1, 0xE1, 0xE1, 0xC8};

WidgetCombatTextbox::WidgetCombatTextbox():
  WidgetCinematicText(&sCombatTextboxDims,76,10,&sCombatTextboxColor,0){
  this->locked = false;
  this->portSide = -1;   // PORT (stage H5): the portrait and the text at the window's left side when wide (the box's band spans it)
  this->portraitBG = Utilities::AddBorg8Widget(this,loadBorg8(BORG8_PortraitHighlight),0x14,0xae);
  this->speakerPortrait = WigetB8Blank;
  this->speakerPortrait->SetCoords(0x1a,0xb4);
  this->Link(this->speakerPortrait);
  this->speakerId = 0;
}

// PORT (Q49, the art audit's pick 1): the text's right edge for the shift the box's side scope gives (0 in 4:3, the
// window's extra width past 4:3 and a 10 px tuck when wide). The radar moves right by as much as the text moves left,
// so the column grows by twice the shift (the 4:3 gap to the radar kept), up to the screen's edge: 241 in 4:3 (as
// shipped), 315 at 16:9 (239 pixels of column for 165: BATTLE TEXT's lines take two rows where they took three).
int CombatTextbox_TextRight(float shift){
  int right = (int)sCombatTextboxDims[2] - 5;   // (as WidgetCinematicText bounds it: 241)
  if (shift > 0.0f) right += (int)(2.0f * shift);
  return right > SCREEN_WIDTH - 5 ? SCREEN_WIDTH - 5 : right;
}

// Frees both portrait widgets (the base class frees the rest).
WidgetCombatTextbox::~WidgetCombatTextbox(){
  free_borg8_widget(portraitBG);
  free_borg8_widget(speakerPortrait);
}

// Shows portrait image `borg8` (unless locked or already shown).
void WidgetCombatTextbox::SetPortrait(u32 borg8){
  if ((!locked) && (borg8 != speakerId)) {
    speakerId = borg8;
    free_borg8_widget(speakerPortrait);
    Borg8Header *img = loadBorg8(borg8);
    speakerPortrait->borg8 = img;
    speakerPortrait->SetWidth(img->dat.Width);
    speakerPortrait->SetHeight(img->dat.Height);
  }
}

// Shows a message (unless locked).
void WidgetCombatTextbox::SetText(char *txt){
  if (!locked) {
    WidgetCinematicText::SetText(txt);
    // PORT (N5): with SPELL DETAILS on, the log says how tall each message is (the box holds 40 px: three lines)
    if (Port_Enhanced(PORT_ENH_SPELL_DETAILS)) Port_Log("combat box: %d px: %s", textW->GetHeight(), txt);
  }
}

// Freezes text and portrait.
void WidgetCombatTextbox::Lock(){locked=true;}
