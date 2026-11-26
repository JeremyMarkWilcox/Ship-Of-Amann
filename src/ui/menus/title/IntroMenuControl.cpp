// =============================================================================
// UI menus: the title menu's button functions
//
// The title menu (IntroMenu, "Press Start", "New Game / Load Game / Options")
// passes each controller button to the widget it shows at the moment (the
// substruct's page), then acts on the result for its current state: open the
// start menu, start or load a game, confirm the hero's name, close the
// options.
//
// Used by: IntroMenu (introMenu.cpp sets these as its button functions).
//
// ROM: 0x44AF0-0x44EE0 (Rev 1); yaml name "introMenuControl"
// =============================================================================
// BUILD: introMenuControl 44af0
// =============================================================================

#include "port/quit.h"
#include "globals.h"
#include "ui/widgets/optionsMenu.h"   // PORT (Q65): the ALL switch

// The title menu's own data (w1 is the title menu).
#define IntroWSub ((IntroMenuSub*)w1->substruct)

// The menu sounds.
#define SFX_MOVE 0x73B
#define SFX_SELECT 0x740
#define SFX_BACK 0x741

// Left: pass it on.
BaseWidget* IntroMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page->LeftFunc();
}

// Right: pass it on.
BaseWidget* IntroMenu_RightFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page->RightFunc();
}

// C-left / C-right (PORT, stage I3): the options page's groups.
BaseWidget* IntroMenu_CLeftFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page ? IntroWSub->page->CLeftFunc() : NULL;
}
BaseWidget* IntroMenu_CRightFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page ? IntroWSub->page->CRightFunc() : NULL;
}
// C-up (PORT, Q65): on an options page showing the enhancements' ALL line (the new-game page's BATTLE, RULES and
// HELPERS) the ALL switch; elsewhere Up, as before (K4b).
BaseWidget* IntroMenu_CUpFunc(BaseWidget* w0, BaseWidget* w1) {
    BaseWidget* page = IntroWSub->page;
    if (page && page->CUpButtonFunc == options_func_CUp && ((OptionsConfigSubstruct*)page->substruct)->AllHint)
        return page->CUpFunc();
    return IntroMenu_UpFunc(w0, w1);
}
// L / R (PORT, stage I4): the same, for the options page's groups.
BaseWidget* IntroMenu_LFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page ? IntroWSub->page->LFunc() : NULL;
}
BaseWidget* IntroMenu_RFunc(BaseWidget* w0, BaseWidget* w1) {
    return IntroWSub->page ? IntroWSub->page->RFunc() : NULL;
}

// Up: click, and pass it on.
BaseWidget* IntroMenu_UpFunc(BaseWidget* w0, BaseWidget* w1) {
    IntroMenuSub* sub = IntroWSub;
    PLAYSFX(SFX_MOVE, 0, 1.0, 30, 0);
    return sub->page->UpFunc();
}

// Down: click, and pass it on.
BaseWidget* IntroMenu_DownFunc(BaseWidget* w0, BaseWidget* w1) {
    IntroMenuSub* sub = IntroWSub;
    PLAYSFX(SFX_MOVE, 0, 1.0, 30, 0);
    return sub->page->DownFunc();
}

// B: go back one step.
BaseWidget* IntroMenu_BFunc(BaseWidget* w0, BaseWidget* w1) {
    IntroMenuSub* sub = IntroWSub;
    BaseWidget* result = sub->page->BFunc();
    PLAYSFX(SFX_BACK, 0, 1.0, 60, 0);
    switch (sub->menuState) {
        case IntroM_processIntoMenu:
            break;
        case IntroM_NameEntry:
            if (result == NULL) return w1;
            // (no name: fall through to the start menu)
        case IntroM_StartGameMenu:
            gGlobals.title.titleScreen->ShowStartGameMenu();
            break;
        case IntroM_ContPakMenu:
            gGlobals.title.titleScreen->ShowStartGameMenu();
            return result;
        case IntroM_ConfigMenu:
            gGlobals.title.titleScreen->CloseConfig(result);
            break;
        case IntroM_NewGameSettings:   // PORT (N10): back to the name
            if (result == NULL) return NULL;
            gGlobals.title.titleScreen->NamePlayer();
            break;
        default:
            return NULL;
    }
    return w1;
}

// Start: choose, like A.
BaseWidget* IntroMenu_StartFunc(BaseWidget* w0, BaseWidget* w1) {
    IntroMenuSub* sub = IntroWSub;
    BaseWidget* result = sub->page->StartFunc();
    switch (sub->menuState) {
        case IntroM_StartGameMenu:
            gGlobals.title.titleScreen->ShowStartGameMenu();
            break;
        case IntroM_processIntoMenu:
            gGlobals.title.titleScreen->ProcessIntroMenu(result);
            if (Port_QuitJustAsked()) {   // PORT (S9): Quit Game's box opened: nothing for the title's loop to free
                PLAYSFX(SFX_SELECT, 0, 1.0, 60, 0);
                return NULL;
            }
            break;
        case IntroM_NameEntry:
            gGlobals.title.titleScreen->ConfirmName(result);
            break;
        case IntroM_ConfigMenu:
            gGlobals.title.titleScreen->CloseConfig(result);
            break;
        case IntroM_NewGameSettings:   // PORT (N10): begin
            if (result == NULL) return NULL;
            sub->menuState = IntroM_NewGame;
            break;
        case IntroM_ContPakMenu:
        default:
            return NULL;
    }
    PLAYSFX(SFX_SELECT, 0, 1.0, 60, 0);
    return w1;
}

// A: choose the highlighted entry.
BaseWidget* IntroMenu_AFunc(BaseWidget* w0, BaseWidget* w1) {
    IntroMenuSub* sub = IntroWSub;
    BaseWidget* result = sub->page->AFunc();
    switch (sub->menuState) {
        case IntroM_StartGameMenu:
            gGlobals.title.titleScreen->ShowStartGameMenu();
            break;
        case IntroM_processIntoMenu:
            gGlobals.title.titleScreen->ProcessIntroMenu(result);
            if (Port_QuitJustAsked()) {   // PORT (S9): Quit Game's box opened: nothing for the title's loop to free
                PLAYSFX(SFX_SELECT, 0, 1.0, 60, 0);
                return NULL;
            }
            break;
        case IntroM_NameEntry:
            gGlobals.title.titleScreen->ConfirmName(result);
            break;
        case IntroM_ContPakMenu:
            sub->menuState = IntroM_State10;
            return result;
        case IntroM_ConfigMenu:
            gGlobals.title.titleScreen->CloseConfig(result);
            break;
        case IntroM_NewGameSettings:   // PORT (N10): a row stepped (nothing to do), or BEGIN chosen
            if (result == NULL) return NULL;
            sub->menuState = IntroM_NewGame;
            break;
        default:
            return NULL;
    }
    PLAYSFX(SFX_SELECT, 0, 1.0, 60, 0);
    return w1;
}
