// =============================================================================
// Menus: the pause menu's callbacks and buttons ("BigAssMenu")
//
// The pause menu has three sections (options, the party "doll" menu, the
// calendar). This file holds
//   - its fade callbacks: while the 3D background scene animates they slide the
//     screen (gGlobals.pause.scrollLocation) from where the section sits to
//     where it should be, frame by frame, and point the scene's camera; when the
//     animation ends they set the widget's state so the menu goes on:
//     bigAssOpenCallback_1 (opening), bigAssOpenCallback (closing; after a shop
//     or training screen it also brightens the screenshot tint), PauseMenuClose1
//     and PauseMenuClose2 (fade the party menu's lists and barter widget in/out);
//   - its button callbacks: L or Z scrolls to the section on the left, R to the
//     one on the right (with a sound and a new background picture); the other
//     buttons are passed on to the section that is shown, unless the menu is
//     still scrolling or the party menu is animating.
//
// Used by: PauseWidget (widget/bigAssMenu) sets these as its callbacks.
//
// ROM: 0x2FD00-0x30B60 (Rev 1), yaml piece widget/bigAssMenuOpen (one original
// file: the old border 0x30264 to widget/bigAssMenuFuncs was not 16-byte aligned).
// Data: gPauseFadeRestart (.data) waits in src/pending_globals/BigAssMenuOpen.cpp.
// =============================================================================
// BUILD: widget/bigAssMenuOpen 2fd00   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "port/shop_equip.h"   // PORT (U99)
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/Utilities.h"
#include "engine/crash.h"
#include "borg/n64Borg.h"
#include "borg/SceneData.h"
#include "ui/widgets/WorldMap.h"
#include "audio/SFX.h"

// When set, PauseMenuClose1 starts the fade from alpha 0 (was DAT_800ed540).
extern u32 gPauseFadeRestart;

// Point the pause menu scene's camera and play its animation one frame on.
#define PAUSE_SCENE_STEP(sub)                                                      \
    Borg7_TickAnimation((sub)->borg7, 1);                                          \
    Scene::MatrixASetPos((sub)->sceneDat, (sub)->scrollSpeed, 0.0f, 0.0f);         \
    Scene::LookAt((sub)->sceneDat, (sub)->camPos.x, (sub)->camPos.y, (sub)->camPos.z, \
                  0.0f, -100.0f, 0.0f, 0.0f, 0.0f, -1.0f)

// Opening: slide from the section's place to the menu, in animation frames start..end.
u8 bigAssOpenCallback_1(BaseWidget* w) {
    PauseVars* pause = &gGlobals.pause;
    pause_Substruct* sub = (pause_Substruct*)w->substruct;
    if (!sub->isScrolling) {
        u32 start = 0;   // animation frames of the slide
        s32 end = 0;
        s32 fromX = 0;   // where the screen starts
        s32 fromY = 0;
        s32 toY = 0;     // where it ends (x always ends at 0)
        u16 frame = sub->sceneDat->aniTime;
        switch (sub->PauseMenuSection) {
        case 0:
            start = 8;
            end = 36;
            fromX = SCREEN_WIDTH;
            fromY = SCREEN_WIDTH;
            toY = SCREEN_WIDTH;
            break;
        case 1:
            start = 36;
            end = 55;
            fromX = SCREEN_CENTERW;
            fromY = SCREEN_CENTERW;
            toY = SCREEN_WIDTH;
            break;
        case 2:
            start = 6;
            end = 35;
            fromY = -5;
            toY = SCREEN_WIDTH;
            break;
        default:
            CRASH("bigassOpenCallBack", "unknown screen");
        }
        pause->scrollLocation[0] = fromX;
        pause->scrollLocation[1] = fromY;
        if (start < frame) {
            float steps = (s32)(end - start);
            float dx = -fromX / steps * (s32)(frame - start);
            float dy = (toY - fromY) / steps * (s32)(frame - start);
            pause->scrollLocation[0] = fromX + (s32)dx;
            pause->scrollLocation[1] = fromY + (s32)dy;
            if (frame >= sub->borg7->current->b6->dat->aniLength) {
                w->state = WidgetS_FadedIn;
                // PORT (Jeremy's report 2026-12-14-174248): the slide's last step lands where the frames ran out,
                // short of its end when the animation is shorter than `end` (a shop: the clip stopped near x 303 and
                // cut the rope's green potion): finish it
                pause->scrollLocation[0] = 0;
                pause->scrollLocation[1] = toY;
            }
        }
        PAUSE_SCENE_STEP(sub);
    }
    return w->state;
}

// Fade the party menu's lists and barter widget in (60 alpha steps per frame).
u8 PauseMenuClose1(BaseWidget* w) {
    PauseVars* pause = &gGlobals.pause;
    pause_Substruct* sub = (pause_Substruct*)w->substruct;
    if (!sub->isScrolling) {
        pause->scrollLocation[0] = 0;
        pause->scrollLocation[1] = SCREEN_WIDTH;
        u8 alpha = sub->dollmenu->lists->col.A;
        if (gPauseFadeRestart) {
            alpha = 0;
            gPauseFadeRestart = false;
        } else if (alpha < 195) {
            alpha += 60;
        } else {
            alpha = 0xFF;
            w->state = WidgetS_FadedIn;
            gPauseFadeRestart = true;
        }
        Utilities::SetAlpha(sub->dollmenu->lists, alpha);
        sub->dollmenu->lists->Tick();
        Utilities::SetAlpha(sub->dollmenu->barter_widget, alpha);
        sub->dollmenu->barter_widget->Tick();
    }
    return w->state;
}

// Closing: slide from the menu back to the section's place, in frames start..end.
u8 bigAssOpenCallback(BaseWidget* w) {
    PauseVars* pause = &gGlobals.pause;
    pause_Substruct* sub = (pause_Substruct*)w->substruct;
    if (!sub->isScrolling) {
        u32 start = 0;   // animation frames of the slide
        s32 end = 0;
        s32 toX = 0;     // where the screen ends (x always starts at 0)
        s32 fromY = 0;
        s32 toY = 0;
        u16 frame = sub->sceneDat->aniTime;
        switch (sub->PauseMenuSection) {
        case 0:
            start = 1;
            end = 31;
            toX = SCREEN_WIDTH;
            fromY = SCREEN_WIDTH;
            toY = SCREEN_WIDTH;
            break;
        case 1:
            start = 1;
            end = 14;
            toX = SCREEN_CENTERW;
            fromY = SCREEN_WIDTH;
            toY = SCREEN_CENTERW;
            break;
        case 2:
            start = 2;
            end = 32;
            fromY = SCREEN_WIDTH;
            break;
        default:
            CRASH("bigassOpenCallBack", "unknown screen");
        }
        pause->scrollLocation[0] = 0;
        pause->scrollLocation[1] = fromY;
        if (start < frame) {
            float steps = (s32)(end - start);
            float width = toX;
            s32 rise = toY - fromY;
            float dx = width / steps * (s32)(frame - start);
            float dy = rise / steps * (s32)(frame - start);
            pause->scrollLocation[0] = (s32)dx;
            pause->scrollLocation[1] = fromY + (s32)dy;
            if (frame >= sub->borg7->current->b6->dat->aniLength) {
                // after a shop or the trainer the background screenshot is tinted:
                // brighten it back to white, 10 steps per frame
                if ((u8)(gGlobals.gameStateA - GameStateA_6) < 2) {
                    pause->screenshotTint.B = 0xFF;
                    pause->screenshotTint.G = 0xFF;
                    pause->screenshotTint.R = 0xFF;
                }
                if (pause->screenshotTint.R == 0xFF) {
                    w->state = WidgetS_Closed;
                } else {
                    if (pause->screenshotTint.R < 0xF5) pause->screenshotTint.R = pause->screenshotTint.R + 10;
                    else pause->screenshotTint.R = 0xFF;
                    pause->screenshotTint.G = pause->screenshotTint.R;
                    pause->screenshotTint.B = pause->screenshotTint.R;
                }
                return w->state;
            }
        }
        PAUSE_SCENE_STEP(sub);
    }
    return w->state;
}

#define SECTION_OPTIONS 0
#define SECTION_PARTY 1
#define SECTION_CALENDAR 2

#define SFX_SCROLL_LEFT 0x74D
#define SFX_SCROLL_RIGHT 0x74E
#define SFX_MOVE 0x73B
#define SFX_SELECT 0x740
#define SFX_BACK 0x741

// Fade the party menu's lists out (60 alpha steps per frame), then close.
u8 PauseMenuClose2(BaseWidget* w) {
    pause_Substruct* sub = (pause_Substruct*)w->substruct;
    if (!sub->isScrolling) {
        u8 alpha = sub->dollmenu->lists->col.A;
        if (alpha > 60) {
            alpha -= 60;
        } else {
            alpha = 0;
            w->state = WidgetS_Closed;
        }
        Utilities::SetAlpha(sub->dollmenu->lists, alpha);
        sub->dollmenu->lists->Tick();
    }
    return w->state;
}

// Can the shown section take a button now? (Not while the party menu animates,
// nor, on the options section, while one of its sub-menus is open.)
#define PARTY_MENU_BUSY(sub) ((sub)->PauseMenuSection == SECTION_PARTY && (sub)->dollmenu->IsAnimated())

// L or Z: scroll to the section on the left.
// PORT (N1): is the Options section's settings page (not its scroll menu) open? Then L / R (Z) page its groups, as
// they do on the title screen (stage I4), instead of doing nothing (the ROM: L never left the Options section).
static bool PauseOptionsPageOpen(pause_Substruct* sub) {
    if (sub->PauseMenuSection != SECTION_OPTIONS || sub->isScrolling) return false;
    WidgetOptionsSubstruct* options = (WidgetOptionsSubstruct*)sub->optionsMenu->substruct;
    return options->page != options->ScrollMenu;
}

// PORT (U99, Q90): Z: in a shop, equip the party's highlighted pack row on the member shown (port/shop_equip.h);
// anywhere else what the ROM's Z did (L's function)
BaseWidget* bigAssMenu_PortZFunc(BaseWidget* w0, BaseWidget* w1) {
    if (BarterPauseState) {
        Port_ShopEquipZ();
        return NULL;
    }
    return bigAssMenu_LZFunc(w0, w1);
}

BaseWidget* bigAssMenu_LZFunc(BaseWidget* w0, BaseWidget* w1) {
    if (DefaultPauseState || CombatPauseState) {
        pause_Substruct* sub = (pause_Substruct*)w1->substruct;
        if (PauseOptionsPageOpen(sub)) { sub->pauseMenuSections[sub->PauseMenuSection]->CLeftFunc(); return NULL; }   // PORT (N1): L pages the settings' groups, as C-left
        if (sub->PauseMenuSection == SECTION_OPTIONS) return NULL;
        if (sub->isScrolling) return NULL;
        if (PARTY_MENU_BUSY(sub)) return NULL;
        if (sub->PauseMenuSection == SECTION_OPTIONS) {
            WidgetOptionsSubstruct* options = (WidgetOptionsSubstruct*)sub->optionsMenu->substruct;
            if (options->page != options->ScrollMenu) return NULL;
        }
        sub->PauseMenuSection--;
        sub->scrollTargetX = SCREEN_WIDTH;
        sub->backgroundImage->SetBorg8(loadBorg8(pause_menu_borg8[sub->PauseMenuSection]), false);
        sub->backgroundImage->SetCoords(-SCREEN_WIDTH, 0);
        sub->scrollfloat = (scroll_floats[sub->PauseMenuSection] - sub->scrollSpeed) /
                           (float)((sub->scrollTargetX - sub->scrollX) / sub->scrollStep);
        sub->pauseMenuSections[sub->PauseMenuSection]->LFunc();
        sub->isScrolling = true;
        PLAYSFX(SFX_SCROLL_LEFT, 0, 1.0f, 120, 0);
    }
    return NULL;
}

// R: scroll to the section on the right (not in combat, not to the calendar in combat).
BaseWidget* bigAssMenu_RFunc(BaseWidget* w0, BaseWidget* w1) {
    // written this way to match the original: early returns, so the pause state is read
    // again for the CombatPauseState test below
    if (!(DefaultPauseState || CombatPauseState)) return NULL;
    if (gGlobals.pause.isCombatPause) return NULL;
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->PauseMenuSection == SECTION_CALENDAR) return NULL;
    if (CombatPauseState && sub->PauseMenuSection == SECTION_PARTY) return NULL;
    if (PauseOptionsPageOpen(sub)) { sub->pauseMenuSections[sub->PauseMenuSection]->CRightFunc(); return NULL; }   // PORT (N1): R pages the settings' groups, as C-right
    if (sub->isScrolling) return NULL;
    if (PARTY_MENU_BUSY(sub)) return NULL;
    if (sub->PauseMenuSection == SECTION_OPTIONS) {
        WidgetOptionsSubstruct* options = (WidgetOptionsSubstruct*)sub->optionsMenu->substruct;
        if (options->page != options->ScrollMenu) return NULL;
    }
    sub->PauseMenuSection++;
    sub->scrollTargetX = -SCREEN_WIDTH;
    sub->backgroundImage->SetBorg8(loadBorg8(pause_menu_borg8[sub->PauseMenuSection]), false);
    sub->backgroundImage->SetCoords(SCREEN_WIDTH, 0);
    sub->scrollfloat = -(scroll_floats[sub->PauseMenuSection] - sub->scrollSpeed) /
                       (float)((sub->scrollTargetX - sub->scrollX) / sub->scrollStep);
    sub->pauseMenuSections[sub->PauseMenuSection]->RFunc();
    sub->calendar->map->pieceAlpha = 0;
    sub->isScrolling = true;
    PLAYSFX(SFX_SCROLL_RIGHT, 0, 1.0f, 120, 0);
    return NULL;
}

// D-pad left: pass on to the shown section.
BaseWidget* bigAssMenu_LeftFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (PARTY_MENU_BUSY(sub)) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->LeftFunc();
    return NULL;
}

// D-pad right: pass on to the shown section.
BaseWidget* bigAssMenu_RightFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (PARTY_MENU_BUSY(sub)) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->RightFunc();
    return NULL;
}

// D-pad up: pass on to the shown section, with a sound.
BaseWidget* bigAssMenu_UpFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (PARTY_MENU_BUSY(sub)) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->UpFunc();
    PLAYSFX(SFX_MOVE, 0, 1.0f, 30, 0);
    return NULL;
}

// D-pad down: pass on to the shown section, with a sound.
BaseWidget* bigAssMenu_DownFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (PARTY_MENU_BUSY(sub)) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->DownFunc();
    PLAYSFX(SFX_MOVE, 0, 1.0f, 30, 0);
    return NULL;
}

// C-left: pass on to the shown section.
BaseWidget* bigAssMenu_CLeftFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->CLeftFunc();
    return NULL;
}

// C-right: pass on to the shown section.
BaseWidget* bigAssMenu_CRightFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->CRightFunc();
    return NULL;
}

// C-up: pass on to the shown section.
BaseWidget* bigAssMenu_CUpFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->CUpFunc();
    return NULL;
}

// C-down: pass on to the shown section.
BaseWidget* bigAssMenu_CDownFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    sub->pauseMenuSections[sub->PauseMenuSection]->CDownFunc();
    return NULL;
}

// B: pass on to the shown section once the background animation stands still.
BaseWidget* bigAssMenu_BFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (sub->borg7->currentAni != 0) return NULL;
    BaseWidget* ret = sub->pauseMenuSections[sub->PauseMenuSection]->BFunc();
    if (ret) ret->varU16 = 0;
    PLAYSFX(SFX_BACK, 0, 1.0f, 60, 0);
    return ret;
}

// A: pass on to the shown section once the background animation stands still.
BaseWidget* bigAssMenu_AFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (sub->borg7->currentAni != 0) return NULL;
    BaseWidget* ret = sub->pauseMenuSections[sub->PauseMenuSection]->AFunc();
    PLAYSFX(SFX_SELECT, 0, 1.0f, 60, 0);
    return ret;
}

// Start: pass on to the shown section once the background animation stands still.
BaseWidget* bigAssMenu_StartFunc(BaseWidget* w0, BaseWidget* w1) {
    pause_Substruct* sub = (pause_Substruct*)w1->substruct;
    if (sub->isScrolling) return NULL;
    if (sub->borg7->currentAni != 0) return NULL;
    BaseWidget* ret = sub->pauseMenuSections[sub->PauseMenuSection]->StartFunc();
    if (ret && sub->PauseMenuSection != SECTION_CALENDAR) ret->varU16 = 0;
    PLAYSFX(SFX_BACK, 0, 1.0f, 60, 0);
    return ret;
}
