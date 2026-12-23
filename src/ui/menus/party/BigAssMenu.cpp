// =============================================================================
// Menus: the pause menu (PauseWidget, the "BigAssMenu")
//
// The pause menu has three pages side by side: options (0), the party
// ("doll" menu, 1) and the calendar (2). L/R and the C buttons scroll between
// them (see BigAssControl.cpp for the button functions). Behind the pages a
// 3D scene (a Borg7 animation) plays, and a background picture slides along
// with the pages.
// When the menu is opened in combat (isCombatPause), only the options page
// is built.
//
// Used by: the game states that open the pause menu (trek, combat, shops,
// after a battle).
//
// ROM: 0x2EF80-0x2FD00 (Rev 1)
// Data: constants at 0x800CF2B0-0x800CF2D7 (27.0, -26.0, a debug text,
//   -100.0, -1.0), then PauseWidget's vtable (0x800CF2D8).
// =============================================================================
// BUILD: widget/bigAssMenu 2ef80

#include "globals.h"
#include "port/mods.h"   // PORT: the modded party page's Details
#include "lib/stringN64.h"
#include "debug/N64Print.h"
#include "engine/crash.h"
#include "borg/n64Borg.h"
#include "borg/SceneData.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/Utilities.h"
#include "port/picture.h"   // PORT (stage H3)
#include "port/button_icons.h"   // PORT (U50, Q61)
#include "port/mouse_menu.h"     // PORT (U60)
#include "port/port_log.h"

// The sounds of the pause menu opening and closing.
#define SFX_MENU_OPEN 0x74D
#define SFX_MENU_CLOSE 0x74E

// The 3D scene's camera height, and the scene's start position on page 0.
#define PAUSE_CAMERA_Y 27.0f

// Open the pause menu on page `section`.
PauseWidget::PauseWidget(WidgetHandler* handler, u8 section) : WidgetMenu() {
    BigAssMenu(handler, section);
}

// Close the pause menu: remember the page, free the 3D scene and leave the
// widget handler.
PauseWidget::~PauseWidget() {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    gGlobals.pause.pauseMenuSection = sub->PauseMenuSection;
    if (sub->borg7) {
        Borg7_Free(sub->borg7);
        sub->borg7 = NULL;
        sub->sceneDat = NULL;
    }
    delete sub;
    substruct = NULL;
    Handler->FreeWidget(this);
}

// Build the pause menu: the 3D scene, the background, the pages and the
// button functions. Returns Controller::GetDelay(0).
u32 PauseWidget::BigAssMenu(WidgetHandler* handler, u8 section) {
    Handler = handler;
    bool combatState15 = gGlobals.combatBytes[0] == CombatState_15;   // (what states 15 and 6 mean is not known yet)
    bool gameState6 = gGlobals.gameStateA == 6;
    u32 inCombatPause = gGlobals.pause.isCombatPause;
    u32 sound = 0;
    pause_Substruct* sub = new pause_Substruct;
    substruct = sub;
    sub->scrollX = 0;
    sub->scrollTargetX = 0;
    sub->scrollStep = 10;
    sub->PauseMenuSection = section;
    sub->optionsMenu = NULL;
    sub->dollmenu = NULL;
    sub->calendar = NULL;
    for (u8 i = 0; i < 3; i++) sub->pauseMenuSections[i] = NULL;   // PORT: in a battle only the options page is made, and Render looks at all three
    sub->isScrolling = false;

    // the 3D scene behind the pages
    Borg7Header* scene = loadBorg7(BORG7_PauseMenu, &gGlobals.gameVars.particleHead);
    sub->camPos.x = 0.0f;
    sub->camPos.z = 0.0f;
    sub->camPos.y = PAUSE_CAMERA_Y;
    sub->borg7 = scene;
    sub->sceneDat = scene->sceneDat;
    Scene::SetNearFarPlanes(sub->sceneDat, 1.0f, 256.0f);
    Scene::SetFlag8(sub->sceneDat);
    Scene::SetFlag10(sub->sceneDat);
    Scene::SetFlag4(sub->sceneDat);
    Scene::SetModelTint(sub->sceneDat, COLOR_WHITE);

    // the background pictures: the page's, and an empty one that slides in
    sub->backgroundImage = WigetB8Blank;
    sub->backgroundImage->SetColor(COLOR_WHITE);
    sub->backgroundImage->SetCoords(0, 0);
    sub->backgroundImage->SetWidth(SCREEN_WIDTH);
    sub->backgroundImage->SetHeight(SCREEN_HEIGHT);
    sub->backgroundWidget = WidgetB8(pause_menu_borg8[section]);
    sub->backgroundWidget->SetCoords(0, 0);
    sub->backgroundWidget->SetColor(COLOR_WHITE);
    sub->backgroundWidget->SetWidth(SCREEN_WIDTH);
    sub->backgroundWidget->SetHeight(SCREEN_HEIGHT);
    Link(sub->backgroundWidget);
    Link(sub->backgroundImage);

    switch (section) {
        case 0:
            sound = SFX_MENU_OPEN;
            gGlobals.pause.scrollLocation[0] = SCREEN_WIDTH;
            gGlobals.pause.scrollLocation[1] = SCREEN_WIDTH;
            sub->scrollSpeed = PAUSE_CAMERA_Y;
            if (combatState15) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 22);
            break;
        case 1:
            sound = SFX_MENU_OPEN;
            gGlobals.pause.scrollLocation[0] = SCREEN_CENTERW;
            gGlobals.pause.scrollLocation[1] = SCREEN_CENTERW;
            sub->scrollSpeed = 0.0f;
            if (combatState15) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 10);
            break;
        case 2:
            sound = SFX_MENU_CLOSE;
            gGlobals.pause.scrollLocation[0] = 0;
            gGlobals.pause.scrollLocation[1] = -5;
            sub->scrollSpeed = -26.0f;
            if (combatState15) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 22);
            break;
        default:
            CRASH("BigAssMenu()", "Unknown starting menu type");
    }

    // the pages
    InitOptionsMenu();
    if (inCombatPause == false) {
        if (DefaultPauseState || CombatPauseState) BuildDollMenu(0);
        else BuildDollMenu(2);
        BuildCalendarMenu();
    }
    Handler->AddWidget(this);
    // written this way to match the original (the two empty asm are a last resort: they emit
    // nothing, but their extra uses make GCC give the 1 and the L/Z function the ROM's registers,
    // $v1 and $a0)
    u32 on = true;
    buttonFunc lz = bigAssMenu_LZFunc;
    RButtonFunc = bigAssMenu_RFunc;
    handlerBool = on;
    LeftButtonFunc = bigAssMenu_LeftFunc;
    RightButtonFunc = bigAssMenu_RightFunc;
    UpButtonFunc = bigAssMenu_UpFunc;
    DownButtonFunc = bigAssMenu_DownFunc;
    CLeftButtonFunc = bigAssMenu_CLeftFunc;
    CRightButtonFunc = bigAssMenu_CRightFunc;
    CUpButtonFunc = bigAssMenu_CUpFunc;
    CDownButtonFunc = bigAssMenu_CDownFunc;
    StartButtonFunc = bigAssMenu_StartFunc;
    AButtonFunc = bigAssMenu_AFunc;
    LButtonFunc = lz;   // (L and Z between A and B: written this way to match the original)
    ZButtonFunc = bigAssMenu_PortZFunc;   // PORT (U99, Q90): Z in a shop equips (port/shop_equip.h); else L's job, as the ROM
    BButtonFunc = bigAssMenu_BFunc;
    fadeIn = bigAssOpenCallback_1;
    fadeOut = bigAssOpenCallback;
    if (gameState6) fadeOut = PauseMenuClose2;
    else if (combatState15) fadeIn = PauseMenuClose1;
    PLAYSFX(sound, 0, 1.0f, 60, 0);
    return Controller::GetDelay(0);
}

// Start closing the menu: play the closing animation and sound.
void PauseWidget::bigAssOpenCallback_2() {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    u32 sound = 0;
    bool levelUp = BattleResultsState;
    Gsprintf("isCombatLevelup = %d\n", levelUp);
    N64PRINT(gGlobals.text);
    switch (sub->PauseMenuSection) {
        case 0:
            sound = SFX_MENU_CLOSE;
            if (levelUp) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 11);
            break;
        case 1:
            sound = SFX_MENU_CLOSE;
            if (levelUp) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 19);
            break;
        case 2:
            sound = SFX_MENU_OPEN;
            if (levelUp) Borg7_SetAnimation(sub->borg7, 0);
            else Borg7_SetAnimation(sub->borg7, 11);
            break;
        default:
            CRASH("bigassOpenCallBack", "unknown screen");
    }
    Borg7_TickAnimation(sub->borg7, 1);
    PLAYSFX(sound, 0, 1.0f, 60, 0);
    SetState(WidgetS_Closing);
}

// Build the options page (page 0).
void PauseWidget::InitOptionsMenu() {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    sub->optionsMenu = new WidgetOptionsMenu();
    sub->optionsMenu->varU8 = 0;
    sub->pauseMenuSections[0] = sub->optionsMenu;
    if (gGlobals.pause.cinematicReplay) {   // back from replaying a cutscene: open its list
        sub->optionsMenu->InitMenu(2);
        gGlobals.pause.cinematicReplay = false;
    }
    else sub->optionsMenu->InitMenu(0);
    Utilities::MoveWidget(sub->optionsMenu, (0 - sub->PauseMenuSection) * SCREEN_WIDTH, 0);
    sub->optionsMenu->Tick();
    Link(sub->optionsMenu);
}

// Build the party page (page 1).
void PauseWidget::BuildDollMenu(u8 mode) {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    sub->dollmenu = new WidgetDollMenu(0, mode);
    sub->dollmenu->varU8 = 1;
    sub->pauseMenuSections[1] = sub->dollmenu;
    Utilities::MoveWidget(sub->dollmenu, (1 - sub->PauseMenuSection) * SCREEN_WIDTH, 0);
    sub->dollmenu->Tick();
    Link(sub->dollmenu);
}

// Build the calendar page (page 2).
void PauseWidget::BuildCalendarMenu() {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    sub->calendar = new WidgetCalendar();
    sub->calendar->varU8 = 2;
    sub->pauseMenuSections[2] = sub->calendar;
    Utilities::MoveWidget(sub->calendar, (2 - sub->PauseMenuSection) * SCREEN_WIDTH, 0);
    sub->calendar->Tick();
    Link(sub->calendar);
}

// Take the menu out of the widget handler (it stops getting input).
void PauseWidget::FreeFromHandler() {
    if (handlerBool) {
        handlerBool = false;
        Handler->FreeWidget(this);
    }
}

// Put the menu back into the widget handler.
void PauseWidget::AddToHandler() {
    if (!handlerBool) {
        handlerBool = true;
        Handler->AddWidget(this);
    }
}

// Draw the pages (only the scrolled-to strip), then the 3D scene.
Gfx* PauseWidget::Render(Gfx* g, s16 x0, s16 y0, s16 x1, s16 y1) {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    s16 cx0 = gGlobals.pause.scrollLocation[0], cx1 = gGlobals.pause.scrollLocation[1];
    // PORT (stage H5): in wide the page pictures (the parchment: the page's and the one sliding in) are clipped to
    // the window's span, where the rolls sit, so a page slides in from under the roll rather than appearing at the
    // 4:3 edge; the pages' live widgets keep the 4:3 clip (a neighbouring page's widgets would otherwise show in
    // the margins while the menu is idle). The pictures' own bounds are widened the same way.
    s16 wx0 = (s16)Port_PictureWideX(cx0), wx1 = (s16)Port_PictureWideX(cx1);
    s16 bx0 = (s16)Port_PictureWideX(0.0f), bx1 = (s16)Port_PictureWideX(SCREEN_WIDTH);
    for (BaseWidget* w = child; w != NULL; w = w->siblingR) {
        Port_PictureSideScope side(w->portSide);
        if (w == sub->backgroundWidget || w == sub->backgroundImage) {
            w->boundX0 = bx0;
            w->boundX1 = bx1;
            g = w->Render(g, wx0, y0, wx1, y1);
            // PORT (U50, Q61): BUTTON ICONS: YOURS covers the C-down button painted beside DETAILS with the player's
            // own (while the page is on screen, not sliding past the rolls)
            if (w == sub->backgroundWidget && sub->PauseMenuSection == 1 && sub->scrollX == sub->scrollTargetX) {
                static bool logged = false;
                if (!logged && Port_ButtonIconsEnabled()) {
                    logged = true;
                    Port_Log("button icons: the DETAILS key cap at (%d, %d), the page's picture %d", w->posX + 281,
                             w->posY + 210, w->borg8 ? (int)w->borg8->head.index : -2);
                }
                // (U98g, Jeremy's report 2026-12-03-195908: "add ()s around the K as well": 6 wider to the right for them)
                // (Jeremy, 2026-12-14: with a mod's party page, its Details 6 right and 4 up, on the shop hint's line; the
                // key cap with it: make_titles.py PARTY_WORDS)
                int dx = Port_PartyPageModded() ? 6 : 0, dy = Port_PartyPageModded() ? -4 : 0;
                g = Port_ButtonIconBadge(g, 0x84, w->posX + 281 + dx, w->posY + 210 + dy, w->posX + 298 + dx,
                                         w->posY + 221 + dy, cx0, cx1, true);
            }
        } else {
            // PORT (U60): only the page shown, at rest, gives the mouse its targets
            bool offPage = false;
            for (u8 i = 0; i < 3; i++)
                if (w == sub->pauseMenuSections[i]) offPage = i != sub->PauseMenuSection || sub->isScrolling;
            if (offPage) Port_MouseTargetsOff(true);
            g = w->Render(g, cx0, y0, cx1, y1);
            if (offPage) Port_MouseTargetsOff(false);
        }
    }
    {
        Port_PictureSpanScope span;   // PORT (stage H3): the rolls moved out to the 4:3 page's edges when wide
        g = Borg7_Render(g, ((pause_Substruct*)substruct)->borg7);
    }
    RSPFUNC6(g);
    return g;
}

// Scroll the pages towards scrollTargetX, move the 3D scene and update.
u8 PauseWidget::Tick() {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    if (sub->scrollX != sub->scrollTargetX) {
        s16 dx = 0;
        if (sub->scrollX < sub->scrollTargetX) {   // scrolling right
            if (sub->scrollX <= sub->scrollTargetX - sub->scrollStep) {
                sub->scrollX += sub->scrollStep;
                dx = sub->scrollStep;
            }
            else {   // the last bit
                dx = sub->scrollTargetX - sub->scrollX;
                sub->scrollX = sub->scrollTargetX;
            }
            sub->backgroundImage->SetCoords(sub->scrollX - SCREEN_WIDTH, 0);
        }
        if (sub->scrollX > sub->scrollTargetX) {   // scrolling left
            if (sub->scrollX >= sub->scrollTargetX + sub->scrollStep) {
                sub->scrollX -= sub->scrollStep;
                dx = -sub->scrollStep;
            }
            else {   // the last bit
                sub->scrollX = sub->scrollTargetX;
                dx = 0;
            }
            sub->backgroundImage->SetCoords(sub->scrollX + SCREEN_WIDTH, 0);
        }
        for (u8 i = 0; i < 3; i++) Utilities::MoveWidget(sub->pauseMenuSections[i], dx, 0);
        sub->backgroundWidget->SetCoords(sub->scrollX, 0);
        if (sub->scrollX == sub->scrollTargetX) {   // arrived: the new picture becomes the background
            sub->backgroundWidget->SetBorg8(sub->backgroundImage->borg8, true);
            sub->scrollTargetX = 0;
            sub->scrollX = 0;
            sub->backgroundImage->borg8 = NULL;
            sub->backgroundWidget->SetCoords(0, 0);
        }
        sub->scrollSpeed += sub->scrollfloat;
    }
    else {   // not scrolling
        sub->scrollSpeed = scroll_floats[sub->PauseMenuSection];
        sub->isScrolling = false;
    }
    if (!gOptionsMenuContPak) Borg7_TickAnimation(sub->borg7, 1);
    Scene::MatrixASetPos(sub->sceneDat, sub->scrollSpeed, 0.0f, 0.0f);
    Scene::LookAt(sub->sceneDat, sub->camPos.x, sub->camPos.y, sub->camPos.z,
                  0.0f, -100.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    return TickChildren();
}

// Buttons: the controller pak screen gets them if it is open; on the options
// page, left/right also change the selected setting.
BaseWidget* PauseWidget::Control(controller_aidyn* input) {
    pause_Substruct* sub = (pause_Substruct*)substruct;
    WidgetOptionsSubstruct* options = (WidgetOptionsSubstruct*)sub->optionsMenu->substruct;
    if (options->contPakWidget) return options->contPakWidget->Control(input);
    BaseWidget* result = BaseWidget::Control(input);
    if (result) return result;
    if (sub->PauseMenuSection != 0) return NULL;
    u32 held = input->held;
    if (held & (ANA_LEFT | D_LEFT)) {
        BaseWidget* config = options->optionsConfig;
        if (config) {
            OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)config->substruct;
            if (!configSub->renameOpen && OptionsConfig_SliderSelected(configSub)) return config->LeftFunc();   // PORT (stage I3)
        }
    }
    if (held & (ANA_RIGHT | D_RIGHT)) {
        BaseWidget* config = options->optionsConfig;
        if (config) {
            OptionsConfigSubstruct* configSub = (OptionsConfigSubstruct*)config->substruct;
            if (!configSub->renameOpen && OptionsConfig_SliderSelected(configSub)) return config->RightFunc();   // PORT (stage I3)
        }
    }
    return NULL;
}

// Widget type number.
u32 PauseWidget::GetNumber() {
    return WidgetN_Other;
}
