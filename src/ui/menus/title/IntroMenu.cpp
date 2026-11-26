// =============================================================================
// UI menus: the title menu
//
// IntroMenu is the menu over the title screen's flycam: first the title card
// with a blinking "Press Start", then the start menu (New Game, Load Game,
// Options), the hero's name entry for a new game, the options page and the
// Controller Pak load menu. Each page fades in while the previous one fades
// out, on a dark shadow box made of gradient pictures.
//
// Used by: the title screen game state (titleFlycam.cpp makes it); its button
// functions are in introMenuControl.cpp.
//
// ROM: 0x432E0-0x44AF0 (Rev 1); yaml name "introMenu"
// =============================================================================
// BUILD: introMenu 432e0

#include "port/quit.h"
#include "port/continue.h"
#include "globals.h"
#include "engine/crash.h"
#include "ui/widgets/optionsMenu.h"
#include "ui/widgets/InputMenu.h"
#include "ui/widgets/WidgetText.h"
#include "ui/widgets/WidgetBorg8.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/ContPakData.h"

// The title menu's own data.
#define IntroSub ((IntroMenuSub*)this->substruct)

void IntroMenu_SavedGameLoaded();

// Fill a colour (used for the load menu's colours).
static inline Color32* SetColor32(Color32* c, u8 r, u8 g, u8 b, u8 a) {
    c->R = r;
    c->G = g;
    c->B = b;
    c->A = a;
    return c;
}
void IntroMenu_ExitContPakMenu();

// Make the title menu.
IntroMenu::IntroMenu() : WidgetMenu() {
    InitMenu();
}

// Unlink and free one of the menu's pages.
#define FREE_PAGE(w)                         \
    if (w) {                                 \
        Unlink(w);                           \
        if (w) delete (BaseWidget*)w;        \
        w = NULL;                            \
    }

// Free the title menu and all its pages.
IntroMenu::~IntroMenu() {
    IntroMenuSub* sub = IntroSub;
    FREE_PAGE(sub->StartMenu);
    FREE_PAGE(sub->inputMenu);
    FREE_PAGE(sub->config);
    FREE_PAGE(sub->newGameConfig);   // PORT (N10)
    FREE_PAGE(sub->pakDat);
    FREE_PAGE(sub->titleShadow);
    sub->PressStart = NULL;
    sub->page = NULL;
    delete sub;
    substruct = NULL;
    if (oldShadow) {
        Unlink(oldShadow);
        FREEQW(oldShadow);
    }
    if (shadow) {
        Unlink(shadow);
        FREEQW(shadow);
    }
}

#undef FREE_PAGE

// Set up the menu: no pages yet, the title card, and the button functions.
void IntroMenu::InitMenu() {
    IntroMenuSub* sub = new IntroMenuSub;
    substruct = sub;
    Controller::GetDelay(0);
    sub->config = NULL;
    sub->newGameConfig = NULL;   // PORT (N10)
    sub->inputMenu = NULL;
    sub->StartMenu = NULL;
    sub->pakDat = NULL;
    sub->titleShadow = NULL;
    sub->PressStart = NULL;
    sub->page = NULL;
    sub->oldPage = NULL;
    alpha1 = 0;
    alpha0 = 0;
    blinkTimer = 0;
    pressStartVisible = 0;
    alphaDelta = 20;
    shadow = NULL;
    oldShadow = NULL;
    InitTitleCard();
    LeftButtonFunc = IntroMenu_LeftFunc;
    RightButtonFunc = IntroMenu_RightFunc;
    UpButtonFunc = IntroMenu_UpFunc;
    DownButtonFunc = IntroMenu_DownFunc;
    AButtonFunc = IntroMenu_AFunc;
    BButtonFunc = IntroMenu_BFunc;
    StartButtonFunc = IntroMenu_StartFunc;
    CLeftButtonFunc = IntroMenu_CLeftFunc;     // PORT (stage I3): the options page's groups
    CRightButtonFunc = IntroMenu_CRightFunc;
    LButtonFunc = IntroMenu_LFunc;             // PORT (stage I4): L and R page the groups too
    RButtonFunc = IntroMenu_RFunc;
    CUpButtonFunc = IntroMenu_CUpFunc;         // PORT (K4b, Jeremy): C-up / C-down (the arrow keys) move the title menus too
                                               // (Q65: C-up is the ALL switch on the new-game page's BATTLE, RULES, HELPERS)
    CDownButtonFunc = IntroMenu_DownFunc;
    Tick();
}

// Draw the shadow boxes (old one fading out, new one fading in), the old page, and the menu.
Gfx* IntroMenu::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    IntroMenuSub* sub = IntroSub;
    if (sub->menuState == IntroM_ConfigMenu || sub->menuState == IntroM_NewGameSettings) {   // (N10: the new-game page too)
        // on the options page, the boxes follow the options page or its name entry
        WidgetOptionsConfig* config = sub->menuState == IntroM_ConfigMenu ? sub->config : sub->newGameConfig;
        OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)config->substruct;
        if (configSub->renameOpen) {
            if (oldShadow) Utilities::SetAlpha(oldShadow, config->col.A);
            if (shadow) Utilities::SetAlpha(shadow, configSub->nameEntry->col.A);
        } else if (configSub->nameEntry) {
            if (oldShadow) Utilities::SetAlpha(oldShadow, configSub->nameEntry->col.A);
            if (shadow) Utilities::SetAlpha(shadow, config->col.A);
        } else {
            if (oldShadow) Utilities::SetAlpha(oldShadow, alpha1);
            if (shadow) Utilities::SetAlpha(shadow, config->col.A);
        }
        // (the old box is drawn here, and again below while it is visible)
        if (oldShadow) g = oldShadow->Render(g, x0, y0, x1, y1);
    } else {
        if (oldShadow) Utilities::SetAlpha(oldShadow, alpha1);
    }
    if (oldShadow && oldShadow->col.A) g = oldShadow->Render(g, x0, y0, x1, y1);
    if (sub->oldPage && alpha1) {
        sub->oldPage->Tick();
        g = sub->oldPage->Render(g, x0, y0, x1, y1);
    }
    if (shadow && shadow->col.A) g = shadow->Render(g, x0, y0, x1, y1);
    return RenderChildren(g, x0, y0, x1, y1);
}

// One frame: fade the new page in and the old one out (then free the old box).
u8 IntroMenu::Tick() {
    IntroMenuSub* sub = IntroSub;
    if (sub->page && alpha0 < 255) {
        if (alpha0 < 255 - alphaDelta) alpha0 += alphaDelta;
        else alpha0 = 255;
        Utilities::SetAlpha(sub->page, alpha0);
    }
    if (sub->oldPage && alpha1) {
        if (alphaDelta < alpha1) alpha1 -= alphaDelta;
        else alpha1 = 0;
        Utilities::SetAlpha(sub->oldPage, alpha1);
    }
    if (alpha1 == 0) {
        // the old page has faded out
        if (sub->pakDat && sub->pakDat == sub->oldPage) {
            sub->oldPage = NULL;
            delete sub->pakDat;
            sub->pakDat = NULL;
        }
        Unlink(oldShadow);
        FREEQW(oldShadow);
    }
    if (sub->menuState == IntroM_StartGameMenu) BlinkTimer();
    return TickChildren();
}

// Blink "Press Start" (it fades in with the title card).
void IntroMenu::BlinkTimer() {
    IntroMenuSub* sub = IntroSub;
    if (++blinkTimer > 100) {
        blinkTimer = 70;
        pressStartVisible ^= 1;
    }
    sub->PressStart->col.A = sub->titleShadow->col.A * pressStartVisible;
}

// Make a black shadow box for the area x0..x1, y0..y1, with soft gradient edges.
WidgetBorg8* IntroMenu_ShadowBG(s16 x0, s16 y0, s16 x1, s16 y1) {
    WidgetBorg8* bg = WidgetB8(BORG8_Pixel);
    bg->SetCoords(x0, y0);
    s16 width = x1 - x0;
    bg->SetWidth(width);
    s16 height = y1 - y0;
    bg->SetHeight(height);
    WidgetBorg8* edge = WidgetB8(BORG8_GradientD);
    edge->SetCoords(x0, y0 - edge->GetHeight());
    edge->SetWidth(width);
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientC);
    edge->SetCoords(x0, y1);
    edge->SetWidth(width);
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientA);
    edge->SetCoords(x0 - edge->GetWidth(), y0);
    edge->SetHeight(height);
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientB);
    edge->SetCoords(x1, y0);
    edge->SetHeight(height);
    bg->Link(edge);
    // the corners
    edge = WidgetB8(BORG8_GradientRoundA);
    edge->SetCoords(x0 - edge->GetWidth(), y0 - edge->GetHeight());
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientRoundB);
    edge->SetCoords(x1, y0 - edge->GetHeight());
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientRoundD);
    edge->SetCoords(x0 - edge->GetWidth(), y1);
    bg->Link(edge);
    edge = WidgetB8(BORG8_GradientRoundC);
    edge->SetCoords(x1, y1);
    bg->Link(edge);
    Utilities::SetWidgetColor(bg, 0, 0, 0, 255);
    return bg;
}

// Show the title card with "Press Start".
void IntroMenu::InitTitleCard() {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->titleShadow == NULL) {
        sub->titleShadow = WidgetB8(BORG8_TitleCardShadow);
        sub->titleShadow->SetCoords((SCREEN_CENTERW - 14) - (sub->titleShadow->GetWidth() >> 1),
                                    110 - (sub->titleShadow->GetHeight() >> 1));
        sub->titleShadow->col.A = 0;
        BaseWidget* card = WidgetB8(BORG8_TitleCard);
        card->SetCoords(SCREEN_CENTERW - (sub->titleShadow->GetWidth() >> 1),
                        110 - (sub->titleShadow->GetHeight() >> 1));
        card->col.A = 0;
        sub->titleShadow->Link(card);
    }
    if (sub->PressStart == NULL) {
        sub->PressStart = WidgetB8(BORG8_TitlePressStart);
        sub->PressStart->SetCoords(SCREEN_CENTERW - (sub->PressStart->GetWidth() >> 1),
                                   sub->titleShadow->posY + sub->titleShadow->GetHeight() + 5);
        sub->PressStart->col.A = 0;
        sub->titleShadow->Link(sub->PressStart);
    }
    sub->menuState = IntroM_StartGameMenu;
    sub->page = sub->titleShadow;
    Link(sub->titleShadow);
    alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 0;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 0);
    if (oldShadow) {
        Unlink(oldShadow);
        FREEQW(oldShadow);
    }
    oldShadow = shadow;
    Unlink(shadow);
}

// Show the start menu (New Game, Load Game, Options).
void IntroMenu::ShowStartGameMenu() {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->StartMenu == NULL) {
        sub->StartMenu = StartGameMenu();
        sub->StartMenu->SetColor(COLOR_OFFWHITE);
    }
    u16 x = sub->StartMenu->posX;
    u16 y = sub->StartMenu->posY;
    oldShadow = shadow;
    // PORT (S9, S10): 22 more for each entry past the ROM's three (Autosaves, Quit Game, Continue)
    s16 extra = 22 * (((WSMSub*)sub->StartMenu->substruct)->numChoices - 4);
    shadow = IntroMenu_ShadowBG(x - 66, y - 48, x + 66, y + 68 + extra);
    sub->menuState = IntroM_processIntoMenu;
    sub->page = sub->StartMenu;
    Link(sub->StartMenu);
    alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 255;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 255);
}

// Show the options page.
void IntroMenu::InitOptionsMenu() {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->config == NULL) {
        sub->config = new WidgetOptionsConfig(OptionsPage_Title);
        ((OptionsConfigSubstruct*)sub->config->substruct)->blendSteps = 15;
    }
    OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)sub->config->substruct;
    BaseWidget* audio = configSub->GroupTitle;   // PORT (stage I3): the group's header; the box reaches its last line
    oldShadow = shadow;
    u16 x = audio->posX;
    shadow = IntroMenu_ShadowBG(OPTIONS_LEFT - 16, configSub->headerY - 12, SCREEN_WIDTH - 24, 236);   // (stage I4: the page is wider, with a help line at the foot)
    sub->menuState = IntroM_ConfigMenu;
    sub->page = sub->config;
    Link(sub->config);
    alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 255;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 255);
}

// PORT (N10, Q20): after the hero's name, the "FOR THIS GAME" page: the enhancements a new game starts with (the
// choices kept in the config), and BEGIN. B goes back to the name; A on BEGIN or Start begins.
void IntroMenu::ShowNewGameSettings() {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->newGameConfig == NULL) {
        sub->newGameConfig = new WidgetOptionsConfig(OptionsPage_NewGame);
        ((OptionsConfigSubstruct*)sub->newGameConfig->substruct)->blendSteps = 15;
    }
    OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)sub->newGameConfig->substruct;
    oldShadow = shadow;
    shadow = IntroMenu_ShadowBG(OPTIONS_LEFT - 16, configSub->headerY - 12, SCREEN_WIDTH - 24, 236);
    sub->menuState = IntroM_NewGameSettings;
    sub->page = sub->newGameConfig;
    Link(sub->newGameConfig);
    alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 255;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 255);
}

// Show the name entry for a new game's hero.
void IntroMenu::NamePlayer() {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    if (sub->inputMenu == NULL) sub->inputMenu = new InputMenu(PARTY->Members[0]->name);
    else sub->inputMenu->SetCurrentName(PARTY->Members[0]->name);
    BaseWidget* letters = ((InputWidgetSubStruct*)sub->inputMenu->substruct)->arrayMenu;
    oldShadow = shadow;
    float width = (letters->boundX1 - letters->boundX0) + 8;
    shadow = IntroMenu_ShadowBG(letters->posX - 8, 43, (float)(letters->posX - 8) + width, 179);
    sub->menuState = IntroM_NameEntry;
    sub->page = sub->inputMenu;
    Link(sub->inputMenu);
    alpha0 = 0;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 255;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 255);
}

// A saved game was loaded: fade out and start it.
void IntroMenu_SavedGameLoaded() {
    TitleVars* title = &gGlobals.title;
    title->gameStartOption = 2;
    gGlobals.screenFadeMode = ScreenFade_Out;
    gGlobals.screenFadeSpeed = 1.0f / 20;
}

// The load menu was closed: back to the start menu.
void IntroMenu_ExitContPakMenu() {
    gGlobals.title.titleScreen->ShowStartGameMenu();
}

// Show the Controller Pak load menu.
void IntroMenu::ShowContPakMenu(bool autosaves) {
    IntroMenuSub* sub = IntroSub;
    sub->oldPage = sub->page;
    if (sub->page) {
        Unlink(sub->page);
        sub->page = NULL;
    }
    sub->menuState = IntroM_ContPakMenu;
    if (sub->pakDat == NULL) {
        Color32 col0;
        STACK_PAD(col0);
        Color32 col1;
        STACK_PAD(col1);
        Color32 col2;
        STACK_PAD(col2);
        SetColor32(&col0, COLOR_OFFWHITE);
        col1.R = 100;
        col1.G = 100;
        col1.B = 100;
        col1.A = 100;
        col2.R = 255;
        col2.G = 255;
        col2.B = 255;
        col2.A = 255;
        sub->pakDat = autosaves   // PORT (O2)
            ? WContPakData_Autosaves(51, 24, IntroMenu_SavedGameLoaded, IntroMenu_ExitContPakMenu, &col0, &col1, &col2)
            : WContPakData_Load(51, 24, IntroMenu_SavedGameLoaded, IntroMenu_ExitContPakMenu, &col0, &col1, &col2);
    }
    sub->page = sub->pakDat;
    Link(sub->pakDat);
    oldShadow = shadow;
    WidgetBorg8* box = IntroMenu_ShadowBG(51, 24, 270, 216);
    alpha0 = 0;
    shadow = box;
    Utilities::SetAlpha(sub->page, 0);
    alpha1 = 255;
    if (sub->oldPage) Utilities::SetAlpha(sub->oldPage, 255);
}

// Make the start menu's list: New Game, Load Game, Options.
WidgetScrollMenu* IntroMenu::StartGameMenu() {
    WidgetScrollMenu* scroll = new WidgetScrollMenu(7);
    WidgetBorg8* title = WidgetB8(BORG8_TitleMenui);
    title->SetCoords(SCREEN_CENTERW - (title->GetWidth() >> 1), 75);
    scroll->SetCoords(SCREEN_CENTERW, 115);
    scroll->Link(title);
    scroll->StartButtonFunc = scroll->AButtonFunc;
    if (Port_ContinueAvailable()) scroll->Append(WTextSafe((char*)"Continue"));   // PORT (S10): the newest save
    scroll->Append(WText(gGlobals.CommonStrings[0x9F]));   // New Game
    scroll->Append(WText(gGlobals.CommonStrings[0xA0]));   // Load Game
    scroll->Append(WTextSafe((char*)"Autosaves"));          // PORT (O2)
    scroll->Append(WText(gGlobals.CommonStrings[0xA1]));   // Options
    scroll->Append(WTextSafe((char*)"Quit Game"));          // PORT (S9)
    ((WSMSub*)scroll->substruct)->vSpace = 8;
    scroll->SetFlags(4);
    return scroll;
}

// A start menu entry was chosen.
void IntroMenu::ProcessIntroMenu(BaseWidget* entry) {
    widgetTextSubstruct* text = (widgetTextSubstruct*)entry->substruct;
    IntroMenuSub* sub = IntroSub;
    if (N64strcmp(text->str, "Continue") == 0) {   // PORT (S10): load the newest save, as the Load page does
        if (Port_ContinueLoad()) IntroMenu_SavedGameLoaded();
        return;
    }
    if (N64strcmp(text->str, gGlobals.CommonStrings[0x9F]) == 0) NamePlayer();
    else if (N64strcmp(text->str, gGlobals.CommonStrings[0xA1]) == 0) InitOptionsMenu();
    else if (N64strcmp(text->str, gGlobals.CommonStrings[0xA0]) == 0) sub->menuState = IntroM_LoadGame;
    else if (N64strcmp(text->str, "Autosaves") == 0) sub->menuState = IntroM_Autosaves;   // PORT (O2)
    else if (N64strcmp(text->str, "Quit Game") == 0) Port_QuitAsk(false);   // PORT (S9): asks, the menu stays
    else CRASH("IntroMenu::ProcessIntroMenu()", "Unknown scroll menu item");
}

// The name entry was closed: start the new game (or go back if it was cancelled).
void IntroMenu::ConfirmName(BaseWidget* entry) {
    IntroMenuSub* sub = IntroSub;
    if (entry) {
        if (entry->varU8 == 0) ShowStartGameMenu();
        else ShowNewGameSettings();   // PORT (N10): the "FOR THIS GAME" page before the game begins (was IntroM_NewGame)
    }
}

// Unused.
void Ofunc_IntroMenuNoop() {
}

// The options page (or its name entry) was closed: back to the start menu, or
// resize the shadow box when only the name entry closed.
void IntroMenu::CloseConfig(BaseWidget* w) {
    if (w == NULL) {
        OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)IntroSub->config->substruct;
        oldShadow = shadow;
        if (configSub->renameOpen) {
            // the name entry is open: a box around its letters
            BaseWidget* letters = ((InputWidgetSubStruct*)configSub->nameEntry->substruct)->arrayMenu;
            float width = (letters->boundX1 - letters->boundX0) + 8;
            shadow = IntroMenu_ShadowBG(letters->posX - 8, 43, (float)(letters->posX - 8) + width, 179);
        } else {
            BaseWidget* audio = configSub->GroupTitle;   // PORT (stage I3)
            u16 x = audio->posX;
            shadow = IntroMenu_ShadowBG(OPTIONS_LEFT - 16, configSub->headerY - 12, SCREEN_WIDTH - 24, 236);   // (stage I4: the page is wider, with a help line at the foot)
        }
    } else {
        ShowStartGameMenu();
    }
}

// Controller input (only once the page has faded in): the load menu gets it first; on the
// options page, held left/right also change the volumes.
BaseWidget* IntroMenu::Control(controller_aidyn* input) {
    IntroMenuSub* sub = IntroSub;
    if (alpha0 < 255 || alpha1 != 0) return NULL;
    if (sub->config) {
        u8 a = sub->config->col.A;
        if (a != 0 && a != 255) return NULL;
    }
    if (sub->newGameConfig) {   // (N10)
        u8 a = sub->newGameConfig->col.A;
        if (a != 0 && a != 255) return NULL;
    }
    if (sub->pakDat) return sub->pakDat->Control(input);
    BaseWidget* w = BaseWidget::Control(input);
    if (w) return w;
    if (sub->menuState != IntroM_ConfigMenu) return NULL;
    u32 held = input->held;
    if (held & (ANA_LEFT | D_LEFT)) {
        WidgetOptionsConfig* config = sub->config;
        if (config) {
            OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)config->substruct;
            if (!configSub->renameOpen && OptionsConfig_SliderSelected(configSub)) return config->LeftFunc();   // PORT (stage I3): a slider line
        }
    }
    if (held & (ANA_RIGHT | D_RIGHT)) {
        WidgetOptionsConfig* config = sub->config;
        if (config == NULL) return NULL;
        OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)config->substruct;
        if (configSub->renameOpen) return NULL;
        if (OptionsConfig_SliderSelected(configSub)) return config->RightFunc();
        return NULL;
    }
    return NULL;
}

// The widget type number.
u32 IntroMenu::GetNumber() {
    return WidgetN_Other;
}
