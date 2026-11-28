// =============================================================================
// Game flow: the pause menu game state
//
// When the game pauses (Start on the map, a battle's results, a skill trainer,
// a shop or barter), it takes a picture of the last frame, darkens it slowly,
// and opens the big pause menu ("BigAssMenu") over it. This file runs that
// game state: it reads the controller, draws the darkened picture and the
// menu, and when the menu closes it frees the picture and goes back to the
// map, to combat, to a cinematic or to the title screen.
//
// Used by: the game state machine (Pause_GameState is the pause state), the
// trek (start of a pause), shops and trainers (set_shopkeep_skills,
// build_loot_menu).
//
// ROM: 0x48EE0-0x49BB0 (Rev 1); yaml name "pauseMenu"
// All 12 functions match.
// =============================================================================
// BUILD: pauseMenu 48ee0

#include "globals.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetTrainShop.h"
#include "combat/CombatStruct.h"
#include "save/QuestData.h"
#include "world/ZoneEngine.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "game/game.h"
#include "port/image2d.h"   // PORT (stage F)
#include "port/picture.h"   // PORT (stage H3)
#include "port/gfx_readback.h"   // PORT (U38): the snapshot at the render resolution

// Globals of this file (their data is still in the ROM's data block):
u8 gPauseNextMenuState;   // the pause state to go to when the menu closes  // PORT: was extern (N64 data block). zero in the ROM too (0xDFC70)
u8 gPauseNextTrekState;   // the trek state (gameStateB) to go to when the menu closes  // PORT: was extern (N64 data block). zero in the ROM too (0xDFC71)
u32 gPauseLeaveNextFrame;   // a game was loaded: leave the pause menu next frame  // PORT: was extern (N64 data block). zero in the ROM too (0xDFC74)
u8 some_screenfade_flag;   // a new pause is starting: darken the picture first  // PORT: was extern (N64 data block). initial values from ROM 0xDFC78, filled at start-up (port/data_image.h)
u8 gPauseLeaveNow;   // leave the pause state this frame  // PORT: was extern (N64 data block). zero in the ROM too (0xDFC79)

void func_clearing_shopkeep();
void PauseMenu_MapChoice(u16 choice);
void setGlobalsPointer(BaseWidget* w);
s16 PauseMenu_HandleInput();

// Open the pause menu for the current game state (combat, trainer, battle results, shop or map).
void InitPauseMenu() {
    PauseVars* pause = &gGlobals.pause;
    u8 section = pause->pauseMenuSection;
    switch (gGlobals.gameStateA) {
        case GameStateA_Pause:
            section = 1;
            pause->pauseMenuState = PauseMenuState_Combat;
            break;
        case GameStateA_5:
            section = 1;
            pause->pauseMenuState = PauseMenuState_Train;
            break;
        case GameStateA_7:
            section = 1;
            pause->pauseMenuState = PauseMenuState_Barter;
            break;
        case GameStateA_6:
            section = 1;
            pause->pauseMenuState = PauseMenuState_AfterBattle;
            break;
        case GameStateA_8:
        default:
            pause->pauseMenuState = PauseMenuState_DefaultOpen;
    }
    if (gGlobals.pause.isCombatPause) section = 0;
    pause->BigAssMenu = new PauseWidget(WHANDLE, section);
}

// Darken the paused picture a little (to 0x80). Returns true when it is dark enough.
bool set_screenshot_tint() {
    PauseVars* pause = &gGlobals.pause;
    // (written through `(&gGlobals.pause)->`, the store keeps the full address, as in the ROM)
    (&gGlobals.pause)->pauseMenuState = PauseMenuState_14;
    if (pause->screenshotTint.R > 0x80) {
        if (pause->screenshotTint.R > 0x8A) pause->screenshotTint.R -= 10;
        else pause->screenshotTint.R = 0x80;
        pause->screenshotTint.B = pause->screenshotTint.G = pause->screenshotTint.R;
        return false;
    }
    return true;
}

// Height of the strips at the top and bottom of the paused picture that stay
// visible around the big menu.
#define PAUSE_STRIP_HEIGHT 40

// Draw the paused picture behind the menu (only its top and bottom when the menu covers the rest).
// (The ROM masks the width again, as if it went through a signed short: hence the casts.)
static const float kPortVictoryDim = 230.0f;   // PORT (U78, U78b): the victory's darkening at its fullest (90% of 255:
                                               // Jeremy, it hides the change from the battle's place to the map's)
Gfx* draw_screenshot_background(Gfx* g, u8 state) {
    Port_Image2DScope port2d(PORT_2D_PICTURE);   // PORT (stage F): the 2D filter's kind
    PauseVars* pause = &gGlobals.pause;
    // PORT (stage H3): the snapshot is a photo (always smooth: crisp pixelates the world during the menu's slide-in)
    // and the one picture stretched across a wide window; in a wide window the whole of it is drawn even once the
    // page is up (the game draws only the strips above and below the page then, with black between: the sides of
    // a wide window showed that black)
    Port_PictureMarkSnapshot(pause->screenshot);   // (also its photo mark: N64BorgImageDraw asks Port_PictureIsSnapshot)
    if (gGlobals.pause.screenshot) {
        if (pause->BigAssMenu && pause->BigAssMenu == WHANDLE->GetTail() && state == 3 && !Port_PictureIsWide()) {
            g = Graphics::SomeOtherInit(g, FULL_SCREENSPACE, 0, 0, 0, 0);
            RSPFUNC5(g);
            // the top strip
            g = N64BorgImageDraw(g, gGlobals.pause.screenshot, 0.0, 0.0, 0, 0, (s16)Graphics::GetHRes(),
                                 PAUSE_STRIP_HEIGHT, 1.0f, 1.0f, pause->screenshotTint.R, pause->screenshotTint.G,
                                 pause->screenshotTint.B, pause->screenshotTint.A);
            // the bottom strip
            g = N64BorgImageDraw(g, gGlobals.pause.screenshot, 0.0, Graphics::GetVRes() - PAUSE_STRIP_HEIGHT, 0,
                                 Graphics::GetVRes() - PAUSE_STRIP_HEIGHT, (s16)Graphics::GetHRes(),
                                 Graphics::GetVRes(), 1.0f, 1.0f, pause->screenshotTint.R, pause->screenshotTint.G,
                                 pause->screenshotTint.B, pause->screenshotTint.A);
        } else {
            RSPFUNC5(g);
            g = Borg8_DrawSimple(g, pause->screenshot, 0.0, 0.0, 1.0f, 1.0f, pause->screenshotTint.R,
                                 pause->screenshotTint.G, pause->screenshotTint.B, pause->screenshotTint.A);
            // PORT (Q64, Jeremy: the strips above and below the page black, as on the N64): the victory's picture
            // shows at the window's sides only; the middle (the N64's screen, behind the TRAIN and TREASURE pages) black
            // (two rectangles: one from x 0 to the screen's width would span the wide window, DrawRectangle's H2)
            // (U77b, Jeremy's report 2026-11-28-172906: the black came up before the page and stayed after it closed:
            // now only between the rolls, as wide as the page is open: scrollLocation, the span the page slides in)
            if (gPortSnapshotVictory) {
                s16 bx0 = pause->scrollLocation[0], bx1 = pause->scrollLocation[1];
                if (bx0 < 0) bx0 = 0;
                if (bx1 > SCREEN_WIDTH) bx1 = SCREEN_WIDTH;
                // (U78, Jeremy: "the black bg should cover the entire screen ... Having only the middle is jarring",
                // "not sure if 40 - 70% alpha would look better", then 90%: the whole window darkened, 90% black with the page fully
                // open, fading in and out as it opens and closes; a rectangle from x 0 to the screen's width spans the
                // wide window)
                if (pause->BigAssMenu && bx1 > bx0) {   // (no page yet: none)
                    float open = (float)(bx1 - bx0) / (float)SCREEN_WIDTH;
                    u8 alpha = (u8)(kPortVictoryDim * (open > 1.0f ? 1.0f : open));
                    if (alpha) g = DrawRectangle(g, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 0, alpha);
                }
            }
        }
    } else {
        g = Graphics::SomeOtherInit(g, FULL_SCREENSPACE, 0, 0, 0, 0);
    }
    return g;
}

// The pause state: one frame. Returns the next game state.
u8 Pause_GameState(Gfx** gg) {
    vec3f origin;
    STACK_PAD(origin);
    u8 nextState = gGlobals.gameStateA;
    Gfx* g = *gg;
    if (some_screenfade_flag && set_screenshot_tint()) {
        InitPauseMenu();
        some_screenfade_flag = false;
    }
    s16 delta = PauseMenu_HandleInput();
    g = Graphics::StartDisplay(g, FULL_SCREENSPACE);
    PauseVars* pause = &gGlobals.pause;
    u8 tickResult = WHANDLE->Tick(delta);
    // (`(&gGlobals.pause)->` and `COMBAT_BLOCK->` keep the full address, as in the ROM)
    switch ((&gGlobals.pause)->pauseMenuState) {
        case PauseMenuState_Combat:
        case PauseMenuState_Train:
        case PauseMenuState_AfterBattle:
        case PauseMenuState_Barter:
        case PauseMenuState_DefaultOpen:
            // the menu is open
            g = draw_screenshot_background(g, tickResult);
            RSPFUNC6(g);
            g = WHANDLE->Render(g, FULL_SCREENSPACE);
            break;
        case PauseMenuState_8:
        case PauseMenuState_11:
            gPauseLeaveNow = true;
            nextState = GameStateA_1;
            break;
        case PauseMenuState_0:
            gPauseLeaveNow = true;
            nextState = GameStateA_0;
            break;
        case PauseMenuState_10:
            gPauseLeaveNow = true;
            nextState = GameStateA_1;
            gGlobals.combatBytes[0] = CombatState_1;
            break;
        case PauseMenuState_9: {
            // back to combat
            CombatBlock* combat = COMBAT_BLOCK;
            nextState = GameStateA_Combat;
            gPauseLeaveNow = true;
            COMBAT_BLOCK->combatBytes[0] = combat->combatBytes[1];
            if (pause->isCombatPause) {
                if (combat->combatBytes[1] != CombatState_20) COMBAT_BLOCK->combatBytes[0] = combat->combatByteMirror;
            }
            break;
        }
        case PauseMenuState_12: {
            // a shop or barter window is open over the menu
            BaseWidget* tail = WHANDLE->GetTail();
            if (tail == gGlobals.pause.BigAssMenu && tail) {
                g = draw_screenshot_background(g, tickResult);
                RSPFUNC6(g);
                g = WHANDLE->Render(g, FULL_SCREENSPACE);
            } else {
                gGlobals.pause.BigAssMenu = NULL;
                gGlobals.gameStateA = GameStateA_7;
                gGlobals.pause.pauseMenuState = gPauseNextMenuState;
                gGlobals.playerCharStruct.gameStateB = gPauseNextTrekState;
                if (gPauseNextMenuState == PauseMenuState_Barter) {
                    nextState = GameStateA_6;
                    pause->BigAssMenu = new PauseWidget(WHANDLE, 1);
                    WHANDLE->Tick(1);
                    g = draw_screenshot_background(g, tickResult);
                    RSPFUNC6(g);
                    g = WHANDLE->Render(g, FULL_SCREENSPACE);
                }
            }
            break;
        }
        case PauseMenuState_13:
            gPauseLeaveNow = true;
            nextState = GameStateA_Cinematic;
            break;
        case PauseMenuState_14:
            g = draw_screenshot_background(g, tickResult);
            break;
    }
    g = N64Print::Draw(g, delta);
    vec3f* listener = &origin;
    origin.x = origin.y = origin.z = 0.0f;
    if (gPlayer) listener = &gPlayer->collision.pos;
    if (gGlobals.gameVars.BGM) DCM::Start(gGlobals.gameVars.BGMIndex, gGlobals.gameVars.BGMID, gGlobals.VolBGM * 255.0f);
    ProcessAudioBubbles(&gGlobals.SFXStruct, listener, 1);
    if (gPauseLeaveNow) {
        // leaving: free the paused picture
        if (gGlobals.pause.screenshot) {
            Port_GfxDropFrame(gGlobals.pause.screenshot->dat.offset);   // PORT (U38): its HD copy first
            FREEQBP(gGlobals.pause.screenshot->dat.offset);
            FREEQBP(gGlobals.pause.screenshot);
        }
        QuestData::FreeSnapshot();
        func_clearing_shopkeep();
        some_screenfade_flag = true;
        gPauseLeaveNow = false;
    }
    *gg = g;
    return nextState;
}

// Send all waiting controller input to the menus; a choice in the menu closes it.
// Returns the frames passed (1 to 6).
s16 PauseMenu_HandleInput() {
    controller_aidyn* input;
    s16 delta = 0;
    if (gPauseLeaveNextFrame) {
        PauseMenu_MapChoice(4);
        gPauseLeaveNextFrame = false;
        gGlobals.pause.pauseMenuState = PauseMenuState_12;
        gGlobals.pause.barterMenu = gGlobals.pause.BigAssMenu;
    }
    if (gGlobals.pause.pauseMenuState == PauseMenuState_12) return 1;
    UINT_800ed580 = false;
    while (Controller::GetInput(&input, 0)) {
        BaseWidget* w = WHANDLE->Control((ControllerFull*)input);
        if (w) {
            if (freeWidgetFunc) {
                freeWidgetFunc(w);
                continue;
            }
            gPauseNextTrekState = gGlobals.playerCharStruct.gameStateB;
            switch (gGlobals.pause.pauseMenuState) {
                case PauseMenuState_Barter:
                    setGlobalsPointer(w);
                    break;
                case PauseMenuState_DefaultOpen:
                    PauseMenu_MapChoice(w->varU16);
                    break;
                case PauseMenuState_AfterBattle:
                    gPauseNextMenuState = PauseMenuState_Barter;
                    gGlobals.pause.BigAssMenu->bigAssOpenCallback_2();
                    gGlobals.combatBytes[0] = CombatState_15;
                    gGlobals.gameStateA = GameStateA_7;
                    break;
                case PauseMenuState_Train:
                    gPauseNextTrekState = GameStateB_3;
                    gPauseNextMenuState = PauseMenuState_10;
                    gGlobals.pause.BigAssMenu->bigAssOpenCallback_2();
                    break;
                case PauseMenuState_Combat:
                    gPauseNextMenuState = PauseMenuState_9;
                    gGlobals.pause.BigAssMenu->bigAssOpenCallback_2();
                    break;
            }
            gGlobals.pause.barterMenu = w;
            gGlobals.pause.pauseMenuState = PauseMenuState_12;
        }
        delta++;
    }
    if (delta < 1) delta = 1;
    if (delta > 6) delta = 6;
    gGlobals.delta = delta;
    return delta;
}

// The pause is over: free the shop's data and reload the map's scenes if needed.
void func_clearing_shopkeep() {
    PauseVars* pause = &gGlobals.pause;
    if (!some_combat_flag_ && !gInTrek) clear_sfx_entries(&gGlobals.SFXStruct, true);
    gOptionsMenuContPak = 0;
    gGlobals.playerCharStruct.current_shopkeep = 0;
    if (!gZoneEngineFreed) {
        no_TP_vec3 = 1;
        loadGameBorgScenes(gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2);
    }
    pause->isCombatPause = false;
    freeWidgetFunc = NULL;
}

// A saved game was loaded (the Options menu's Controller Pak screen): leave the
// pause menu next frame, with a sound, and reset the sky colours.
void PauseMenu_LeaveAfterLoad() {
    gPauseLeaveNextFrame = true;
    PLAYSFX(0x740, 0, 1.0, 60, 0);
    Sky::ResetColors();
}

// A map menu entry was chosen: where to go when the menu closes.
void PauseMenu_MapChoice(u16 choice) {
    switch (choice) {
        case 1:
            gPauseNextTrekState = GameStateB_17;
            gPauseNextMenuState = PauseMenuState_8;
            break;
        case 2:
            gPauseNextMenuState = PauseMenuState_10;
            gPauseNextTrekState = GameStateB_22;
            break;
        case 3:
            gPauseNextTrekState = GameStateB_18;
            gPauseNextMenuState = PauseMenuState_11;
            break;
        case 4:
            gPauseNextTrekState = GameStateB_4;
            gPauseNextMenuState = PauseMenuState_10;
            break;
        case 5:
            gPauseNextTrekState = GameStateB_25;
            gPauseNextMenuState = PauseMenuState_10;
            break;
        default:
            gPauseNextMenuState = PauseMenuState_10;
            gPauseNextTrekState = GameStateB_3;
            break;
    }
    gGlobals.pause.BigAssMenu->bigAssOpenCallback_2();
}

// Close the menu for the shop window `w`.
void setGlobalsPointer(BaseWidget* w) {
    gPauseNextTrekState = GameStateB_3;
    gPauseNextMenuState = PauseMenuState_10;
    gGlobals.pause.BigAssMenu->bigAssOpenCallback_2();
    gGlobals.pause.barterMenu = w;
    gGlobals.pause.pauseMenuState = PauseMenuState_12;
}

// Take the paused picture.
void passto_getSnapshot() {
    GetSnapshot_();
}

// Open a trainer's shop: take the paused picture and set the trainer's skills and spells.
void set_shopkeep_skills(CharSkills* skills, SpellBook* spells) {
    GetSnapshot_();
    gGlobals.pause.shopSkills = skills;
    gGlobals.pause.ShopSpells = spells;
}

// Open a loot (or shop) window: items, gold and shopkeeper; loot gold goes to the party.
void build_loot_menu(GenericInventory* loot, int gold, ItemID shopkeeper) {
    if (gGlobals.pause.screenshot == NULL) GetSnapshot_();
    gGlobals.pause.Shopkeep = shopkeeper;
    gGlobals.pause.shopInv = loot;
    gGlobals.pause.moneypile = gold;
    if (shopkeeper == (ItemID)Item_NONE) PARTY->Gold += gold;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/game_PauseMenu.inc"
