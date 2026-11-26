// =============================================================================
// Menus: the options menu's buttons (WidgetOptions_*)
//
// The button functions WidgetOptionsMenu::InitMenu puts on the options menu.
// The arrows go to the page on show. A on the main list opens the
// chosen page or starts the chosen action (flee, help, credits); B and Start
// go from a page back to the main list, or close the menu from the list.
//
// Used by: WidgetOptionsMenu (src/ui/menus/OptionsMenu.cpp).
//
// ROM: 0x40D60-0x41130 (Rev 1), yaml piece widget/Calendar (its first part;
// WidgetCalendar starts at 0x41130).
// =============================================================================
// BUILD: widget/Calendar 40d60   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "port/quit.h"
#include "globals.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/PauseWidget.h"
#include "engine/crash.h"

// Left: pass on to the page shown.
BaseWidget* WidgetOptions_Left(BaseWidget* w0, BaseWidget* menu) {
    return ((WidgetOptionsSubstruct*)menu->substruct)->page->LeftFunc();
}

// Right: pass on to the page shown.
BaseWidget* WidgetOptions_Right(BaseWidget* w0, BaseWidget* menu) {
    return ((WidgetOptionsSubstruct*)menu->substruct)->page->RightFunc();
}

// C-left / C-right (PORT, stage I3): pass on to the page shown (the settings page's groups).
BaseWidget* WidgetOptions_CLeft(BaseWidget* w0, BaseWidget* menu) {
    BaseWidget* page = ((WidgetOptionsSubstruct*)menu->substruct)->page;
    return page ? page->CLeftFunc() : NULL;
}
BaseWidget* WidgetOptions_CRight(BaseWidget* w0, BaseWidget* menu) {
    BaseWidget* page = ((WidgetOptionsSubstruct*)menu->substruct)->page;
    return page ? page->CRightFunc() : NULL;
}
// C-up (PORT, Q65): pass on to the page shown (the enhancement pages' ALL switch).
BaseWidget* WidgetOptions_CUp(BaseWidget* w0, BaseWidget* menu) {
    BaseWidget* page = ((WidgetOptionsSubstruct*)menu->substruct)->page;
    return page ? page->CUpFunc() : NULL;
}

// Up: pass on to the page shown.
BaseWidget* WidgetOptions_Up(BaseWidget* w0, BaseWidget* menu) {
    return ((WidgetOptionsSubstruct*)menu->substruct)->page->UpFunc();
}

// Down: pass on to the page shown.
BaseWidget* WidgetOptions_Down(BaseWidget* w0, BaseWidget* menu) {
    return ((WidgetOptionsSubstruct*)menu->substruct)->page->DownFunc();
}

// B: on the main list, close the menu; on a page, back to the list (the
// settings page only when it agrees).
BaseWidget* WidgetOptions_BButton(BaseWidget* w0, BaseWidget* menu) {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)menu->substruct;
    pause_Substruct* pause = PauseSub;
    BaseWidget* result = sub->page->BFunc();
    switch (sub->selected) {
        case 0:
            freeWidgetFunc = NULL;
            return menu;
        case 1:
            if (result == NULL) break;
        case 2:
            pause->optionsMenu->MakeScrollList();
            return NULL;
        case 3:
            pause->optionsMenu->MakeScrollList();
            return NULL;
    }
    return NULL;
}

// A: on the main list, opens the chosen page or starts the chosen action.
BaseWidget* PauseMenuSelectCallback(BaseWidget* w0, BaseWidget* menu) {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)menu->substruct;
    pause_Substruct* pause = PauseSub;
    BaseWidget* result = sub->page->AFunc();
    switch (sub->selected) {
        case 0:
            switch (result->varU16) {
                case OptionN_LoadGame:
                    pause->optionsMenu->ContPakLoad();
                    return NULL;
                case OptionN_Autosaves:   // PORT (O2)
                    pause->optionsMenu->ContPakLoad(true);
                    return NULL;
                case OptionN_Quit:   // PORT (S9): asks; the list stays
                    Port_QuitAsk(true);
                    return NULL;
                case OptionN_Config:
                    pause->optionsMenu->InitConfigMenu();
                    return NULL;
                case OptionN_Theatre:
                    pause->optionsMenu->InitTheatreMenu();
                    return NULL;
                case OptionN_SaveGame:
                    pause->optionsMenu->ContPakSave();
                    return NULL;
                case OptionN_Help:
                    menu->varU16 = 3;
                    return menu;
                case OptionN_Flee:
                    gGlobals.combatBytes[1] = CombatState_20;
                    return menu;
                case OptionN_Credits:
                    gGlobals.pause.creditsByte = 1;
                    menu->varU16 = 5;
                    return menu;
                default:
                    CRASH("pauseMenuSelectCallBack", "Unknown pausemenu choice.");
                    return NULL;
            }
        case 2:
            return result;
        case 3:
            return result;
        case 1:
            break;
        default:
            CRASH("pauseMenuSelectCallBack", "Unknown pause menu state");
    }
    return NULL;
}

// Start: on a page, back to the main list (the settings page only when it
// agrees); on the main list, close the menu.
BaseWidget* WidgetOptions_StartButton(BaseWidget* w0, BaseWidget* menu) {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)menu->substruct;
    pause_Substruct* pause = PauseSub;
    if (sub->selected == 0) return menu;
    BaseWidget* result = sub->page->StartFunc();
    switch (sub->selected) {
        case 1:
            if (result == NULL) break;
        case 2:
            pause->optionsMenu->MakeScrollList();
            result = NULL;
    }
    return result;
}
