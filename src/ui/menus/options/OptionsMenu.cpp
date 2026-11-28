// =============================================================================
// Menus: the options menu (WidgetOptionsMenu)
//
// The title screen's and pause screen's "options" page. It shows one of four
// pages at a time and cross-fades between them: the main list (load, save,
// options, flee, theatre, credits, help), the settings page
// (WidgetOptionsConfig), the theatre (TheatreMenu) and the Controller Pak
// load/save screen. The pages are made the first time they are needed and
// kept until the menu closes.
//
// Used by: the title screen and the pause menu (PauseWidget::InitOptionsMenu).
// Its button functions (WidgetOptions_*) are in the next original file.
//
// ROM: 0x3FF50-0x40D60 (Rev 1), yaml piece widget/OptionsMenu.
// =============================================================================
// BUILD: widget/OptionsMenu 3ff50   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "port/mouse_menu.h"   // PORT (U46d)
#include "globals.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/theatreMenu.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/WidgetClipText.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/ContPakData.h"
#include "ui/widgets/Utilities.h"
#include "ui/widgets/textPopup.h"
#include "engine/Controller.h"

#define FADE_STEP 60               // alpha change per frame of the cross-fade
#define SCREEN_CENTER_X 160

// An empty menu; InitMenu fills it.
WidgetOptionsMenu::WidgetOptionsMenu() : WidgetMenu() {}

// Frees the pages that were made.
WidgetOptionsMenu::~WidgetOptionsMenu() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    if (sub->ScrollMenu) {
        this->Unlink(sub->ScrollMenu);
        delete sub->ScrollMenu;
        sub->ScrollMenu = NULL;
    }
    if (sub->theatreMenu) {
        this->Unlink(sub->theatreMenu);
        delete sub->theatreMenu;
        sub->theatreMenu = NULL;
    }
    if (sub->optionsConfig) {
        this->Unlink(sub->optionsConfig);
        delete sub->optionsConfig;
        sub->optionsConfig = NULL;
    }
    if (sub->contPakWidget) {
        this->Unlink(sub->contPakWidget);
        delete sub->contPakWidget;
        sub->contPakWidget = NULL;
    }
    sub->page = NULL;
    sub->oldPage = NULL;
    delete sub;
    this->substruct = NULL;
}

// Opens the menu on page sel (0 list, 1 settings, 2 theatre, 3 Controller Pak).
u32 WidgetOptionsMenu::InitMenu(u8 sel) {
    WidgetOptionsSubstruct* sub = new WidgetOptionsSubstruct;
    this->substruct = sub;
    sub->selected = sel;
    sub->page = NULL;
    sub->ScrollMenu = NULL;
    sub->contPakWidget = NULL;
    sub->optionsConfig = NULL;
    sub->theatreMenu = NULL;
    sub->oldPage = NULL;
    this->alpha1 = 0;
    this->alpha0 = 0;
    switch (sel) {
        case 0: MakeScrollList(); break;
        case 1: InitConfigMenu(); break;
        case 2: InitTheatreMenu(); break;
        case 3: ContPakLoad(); break;
    }
    this->alpha0 = 0xFF;
    Utilities::SetAlpha(sub->page, 0xFF);
    this->LeftButtonFunc = WidgetOptions_Left;
    this->RightButtonFunc = WidgetOptions_Right;
    this->UpButtonFunc = WidgetOptions_Up;
    this->DownButtonFunc = WidgetOptions_Down;
    this->AButtonFunc = PauseMenuSelectCallback;
    this->BButtonFunc = WidgetOptions_BButton;
    this->StartButtonFunc = WidgetOptions_StartButton;
    this->CLeftButtonFunc = WidgetOptions_CLeft;     // PORT (stage I3): the settings page's groups
    this->CRightButtonFunc = WidgetOptions_CRight;
    this->CUpButtonFunc = WidgetOptions_CUp;         // PORT (Q65): the enhancement pages' ALL switch
    return Controller::GetDelay(0);
}

// Draws the page fading out under the menu; frees the Controller Pak page
// once it has faded out.
Gfx* WidgetOptionsMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    if (sub->oldPage && this->alpha1) {
        sub->oldPage->Tick();
        g = sub->oldPage->Render(g, x0, y0, x1, y1);
    }
    else if (sub->contPakWidget && sub->oldPage == sub->contPakWidget && this->state == WidgetS_Running) {
        delete sub->oldPage;
        sub->contPakWidget = NULL;
        sub->oldPage = NULL;
        gOptionsMenuContPak = 0;
    }
    // PORT (U46d): in the pause menu the list page's arrow turns the page (R) for the mouse
    if (sub->portArrow && sub->page && sub->page == sub->ScrollMenu && gGlobals.pause.BigAssMenu) {
        BaseWidget* a = sub->portArrow;
        Port_MouseTarget(PORT_MOUSE_PAGE_ARROW, a, 1, a->posX - 3, a->posY - 3, a->posX + a->GetWidth() + 3, a->posY + a->GetHeight() + 3);
    }
    return this->RenderChildren(g, x0, y0, x1, y1);
}

// Fades the new page in and the old one out.
u8 WidgetOptionsMenu::Tick() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    if (sub->page && this->alpha0 < 0xFF) {
        if (this->alpha0 < 0xFF - FADE_STEP) this->alpha0 += FADE_STEP;
        else this->alpha0 = 0xFF;
        Utilities::SetAlpha(sub->page, this->alpha0);
    }
    if (sub->oldPage && this->alpha1) {
        if (this->alpha1 > FADE_STEP) this->alpha1 -= FADE_STEP;
        else this->alpha1 = 0;
        Utilities::SetAlpha(sub->oldPage, this->alpha1);
    }
    return TickChildren();
}

// Shows the main list (made the first time): title picture, arrow and the
// entries for the title screen or the pause menu.
void WidgetOptionsMenu::MakeScrollList() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    WidgetClipText* entry;
    sub->oldPage = sub->page;
    if (sub->page) {
        this->Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->ScrollMenu == NULL) {
        sub->ScrollMenu = new WidgetScrollMenu(8);   // PORT (O2, S9): room for Autosaves and Quit Game (eight on the map)
        WidgetBorg8* title = WidgetB8(BORG8_TitleMenui);
        title->SetCoords(SCREEN_CENTER_X - (title->GetWidth() / 2), 70);
        sub->ScrollMenu->Link(title);
        // PORT (U73, Jeremy's report 2026-11-28-115944: "I cannot move to the right"): in a battle the pause menu is
        // only this page (BigAssMenu: no party page, no calendar; R does nothing), so its arrow to the right is left out
        if (!gGlobals.pause.isCombatPause) {
            WidgetBorg8* arrow = WidgetB8(BORG8_SliderArrowR);
            arrow->SetCoords(170, 204);
            arrow->SetColor(COLOR_RED1);
            sub->ScrollMenu->Link(arrow);
            sub->portArrow = arrow;   // PORT (U46d)
        }
        if (gGlobals.gameStateA != GameStateA_Pause) {
            entry = WClipTXT(Cstring(OptionsLoadGame));
            entry->varU16 = OptionN_LoadGame;
            sub->ScrollMenu->Append(entry);
            entry = WClipTXT(Cstring(OptionsSaveGame));
            entry->varU16 = OptionN_SaveGame;
            sub->ScrollMenu->Append(entry);
            entry = WClipTXT("Autosaves");   // PORT (O2)
            entry->varU16 = OptionN_Autosaves;
            sub->ScrollMenu->Append(entry);
        }
        entry = WClipTXT(Cstring(OptionsOptions));
        entry->varU16 = OptionN_Config;
        sub->ScrollMenu->Append(entry);
        if (gGlobals.gameStateA != GameStateA_Pause) {
            entry = WClipTXT(Cstring(OptionsTheatre));
            entry->varU16 = OptionN_Theatre;
            sub->ScrollMenu->Append(entry);
            entry = WClipTXT("Credits");
            entry->varU16 = OptionN_Credits;
            sub->ScrollMenu->Append(entry);
            entry = WClipTXT(Cstring(OptionsHelp));
            entry->varU16 = OptionN_Help;
            sub->ScrollMenu->Append(entry);
        }
        else if (gGlobals.encounterDat.canFlee && gGlobals.combatBytes[0] == CombatState_14) {
            entry = WClipTXT(Cstring(OptionsFlee));
            entry->varU16 = OptionN_Flee;
            sub->ScrollMenu->Append(entry);
        }
        entry = WClipTXTSafe("Quit Game");   // PORT (S9): last, on the map and in battle
        entry->varU16 = OptionN_Quit;
        sub->ScrollMenu->Append(entry);
        sub->ScrollMenu->SetCoords(SCREEN_CENTER_X, 110);
        Utilities::SetArrayVSpace(sub->ScrollMenu, 5);
        sub->ScrollMenu->SetFlags(4);
        sub->ScrollMenu->SetColor(COLOR_RED1);
        Utilities::SetScrollMenuColors(sub->ScrollMenu, COLOR_BROWN2, COLOR_PORT_SELECT, 20);
        sub->ScrollMenu->Tick();
        // centre the title and the list together
        u16 height = title->GetHeight() + sub->ScrollMenu->GetHeight() + 16;
        title->posY = (SCREEN_HEIGHT - height) / 2;
        sub->ScrollMenu->posY = title->posY + title->GetHeight() + 16;
    }
    sub->selected = 0;
    sub->page = sub->ScrollMenu;
    this->Link(sub->page);
    this->alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    this->alpha1 = 0xFF;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0xFF);
}

// Shows the settings page (sound, screen, rename).
void WidgetOptionsMenu::InitConfigMenu() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    sub->oldPage = sub->page;
    if (sub->page) {
        this->Unlink(sub->page);
        sub->page = NULL;
    }
    if (!sub->optionsConfig) {
        sub->optionsConfig = new WidgetOptionsConfig(OptionsPage_Pause);
        // PORT (U65, B101): not moved 25 right any more (the game's layout): the port lays the page out at its own
        // places (stage I3/I4), so the rows jumped back left at the first move or scroll ("shift to the left aburtly")
    }
    sub->selected = 1;
    sub->page = sub->optionsConfig;
    this->Link(sub->page);
    this->alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    this->alpha1 = 0xFF;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0xFF);
}

// Shows the theatre (the cinematics seen so far).
void WidgetOptionsMenu::InitTheatreMenu() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    sub->oldPage = sub->page;
    if (sub->theatreMenu == NULL) {
        sub->theatreMenu = new TheatreMenu();
        Utilities::SetScrollMenuColors(sub->theatreMenu, 0x67, 0x46, 0x3C, 0xFA, 0x67, 0x46, 0x3C, 0, 24);
    }
    this->Unlink(sub->page);
    sub->selected = 2;
    sub->page = sub->theatreMenu;
    this->Link(sub->page);
    this->alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    this->alpha1 = 0xFF;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0xFF);
}

// Back from the Controller Pak page to the main list (its "back" callback).
void OptionsMenu_ContPakBack(void) {
    if (gGlobals.pause.BigAssMenu && PauseSub && PauseSub->optionsMenu) {
        PauseSub->optionsMenu->MakeScrollList();
        PLAYSFX(0x741, 0, 1.0, 60, 0);
    }
}

// Shows the Controller Pak "load game" page.
void WidgetOptionsMenu::ContPakLoad(bool autosaves) {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    sub->oldPage = sub->page;
    this->Unlink(sub->page);
    if (!sub->contPakWidget) {
        Color32 title;
        Color32 box;
        Color32 text;
        Color32_Set(&title, COLOR_RED1);
        Color32_Set(&box, COLOR_BROWN2);
        Color32_Set(&text, COLOR_PURPLE1);
        sub->contPakWidget = autosaves   // PORT (O2)
            ? WContPakData_Autosaves(67, 24, PauseMenu_LeaveAfterLoad, OptionsMenu_ContPakBack, &title, &box, &text)
            : WContPakData_Load(67, 24, PauseMenu_LeaveAfterLoad, OptionsMenu_ContPakBack, &title, &box, &text);
    }
    sub->selected = 3;
    sub->page = sub->contPakWidget;
    this->Link(sub->page);
    this->alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    this->alpha1 = 0xFF;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0xFF);
    gOptionsMenuContPak = 1;
}

// Shows the Controller Pak "save game" page.
void WidgetOptionsMenu::ContPakSave() {
    WidgetOptionsSubstruct* sub = (WidgetOptionsSubstruct*)this->substruct;
    sub->oldPage = sub->page;
    this->Unlink(sub->page);
    if (!sub->contPakWidget) {
        Color32 title;
        Color32 box;
        Color32 text;
        Color32_Set(&title, COLOR_RED1);
        Color32_Set(&box, COLOR_BROWN2);
        Color32_Set(&text, COLOR_PURPLE1);
        sub->contPakWidget = WContPakData_Save(67, 24, OptionsMenu_ContPakBack, &title, &box, &text);
    }
    sub->selected = 3;
    sub->page = sub->contPakWidget;
    this->Link(sub->page);
    this->alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    this->alpha1 = 0xFF;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0xFF);
    gOptionsMenuContPak = 1;
}

// The widget kind for the handler: a plain menu part.
u32 WidgetOptionsMenu::GetNumber() {
    return WidgetN_Other;
}
