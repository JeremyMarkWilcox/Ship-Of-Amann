// The combat text box.
// Code: src/combat/ui/CombatTextbox.cpp

#pragma once
#include "dialogue/cinematics.h"
#include "gameclasses/itemID.h"

void CombatTextboxWidget_Init();
void CombatTextboxWidget_Free();
Gfx * CombatTextboxWidget_Tick(Gfx *g, u8 delta);
void CombatTextboxWidget_SetText(char *txt);
void CombatTextboxWidget_Lock(ItemID id);
// PORT (Q49): the text's right edge for its side scope's shift (0 in 4:3): 241 as shipped, up to 315 when wide
int CombatTextbox_TextRight(float shift);

//Extension of cinematic caption box, gives info on fight.
class WidgetCombatTextbox : public WidgetCinematicText{
    public:
    WidgetBorg8 *speakerPortrait;
    WidgetBorg8 *portraitBG;
    u32 speakerId;
    int locked;
    WidgetCombatTextbox();
    ~WidgetCombatTextbox();
    void SetPortrait(u32 borg8);
    void SetText(char* txt);
    void Lock();
};

extern WidgetCombatTextbox* gWidgetCombatTextboxP;
extern ItemID gCombatTextboxSpeaker;