// =============================================================================
// Dialogue: the dialogue box's button functions
//
// The d-pad and A go to the box's scroll menu of answers when it has any.
// A and B return the chosen answer, or the box's text when there are no
// answers (B picks the last answer). In the debug build B could end the
// dialogue; the retail game keeps an empty stub of it.
//
// Used by: DialougeClass (dialougfuncs), which sets them on its menu.
//
// ROM: 0x48CE0-0x48EE0 (Rev 1); yaml name "dialougButtons" (an unnamed
//   segment at 0x507D0 in the debug build)
// =============================================================================
// BUILD: dialougButtons 48ce0

#include "globals.h"
#include "dialogue/dialoug.h"

// Left: passed on to the answers.
BaseWidget* Dialoug_LeftButton(BaseWidget* caller, BaseWidget* box) {
    WidgetScrollMenu* answers = ((DiaMenuSub*)box->substruct)->scrollMenu;
    if (answers && ((WSMSub*)answers->substruct)->numChoices) return answers->LeftFunc();
    return NULL;
}

// Right: passed on to the answers.
BaseWidget* Dialoug_RightButton(BaseWidget* caller, BaseWidget* box) {
    WidgetScrollMenu* answers = ((DiaMenuSub*)box->substruct)->scrollMenu;
    if (answers && ((WSMSub*)answers->substruct)->numChoices) return answers->RightFunc();
    return NULL;
}

// Up: passed on to the answers.
BaseWidget* Dialoug_UpButton(BaseWidget* caller, BaseWidget* box) {
    WidgetScrollMenu* answers = ((DiaMenuSub*)box->substruct)->scrollMenu;
    if (answers && ((WSMSub*)answers->substruct)->numChoices) return answers->UpFunc();
    return NULL;
}

// Down: passed on to the answers.
BaseWidget* Dialoug_DownButton(BaseWidget* caller, BaseWidget* box) {
    WidgetScrollMenu* answers = ((DiaMenuSub*)box->substruct)->scrollMenu;
    if (answers && ((WSMSub*)answers->substruct)->numChoices) return answers->DownFunc();
    return NULL;
}

// A: the highlighted answer, or the text when there are no answers.
BaseWidget* Dialoug_AButton(BaseWidget* caller, BaseWidget* box) {
    DiaMenuSub* sub = (DiaMenuSub*)box->substruct;
    BaseWidget* result = sub->text;
    if (result == NULL) result = sub->shadText;
    WidgetScrollMenu* answers = sub->scrollMenu;
    if (answers && ((WSMSub*)answers->substruct)->numChoices) return answers->AFunc();
    return result;
}

// (Debug build: end the dialogue. Empty in the retail game.)
BaseWidget* Dialoug_DebugEnd(BaseWidget* caller, BaseWidget* box) {
    return NULL;
}

// B: the last answer, or the text when there are no answers.
BaseWidget* Dialoug_BButton(BaseWidget* caller, BaseWidget* box) {
    DiaMenuSub* sub = (DiaMenuSub*)box->substruct;
    BaseWidget* result = sub->text;
    if (result == NULL) result = sub->shadText;
    if (sub->scrollMenu == NULL) return result;
    WSMSub* list = (WSMSub*)sub->scrollMenu->substruct;
    if (list->numChoices == 0) return result;
    return list->items[list->numChoices - 1];
}
