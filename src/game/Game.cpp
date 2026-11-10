// =============================================================================
// Game: the top of the game loop ("appState 1")
//
// appState_1 runs once per frame while the game (not the title screen) is
// active. On the first frame it loads all game databases and sets up a new
// game (init_DBs, some_init_func). Every frame it moves the screen fade one
// step, then hands the frame to the current game state (walking, combat,
// pause menu, dialogue, cinematics, Controller Pak menu, credits...). When a
// state returns 0 the game ends: everything is freed again (clear_DBs).
// Credits_GameState is the game state that shows the end credits.
// (The original file name was ./src/game.cpp.)
//
// Used by: the app's main loop.
//
// ROM: 0x1F9A0-0x20390 (Rev 1)
// =============================================================================
// BUILD: game 1f9a0

#include "game/game.h"
#include "data/weapondb.h"
#include "ui/widgets/credits.h"
#include "ui/widgets/handler.h"
#include "data/armordb.h"
#include "data/chestdb.h"
#include "data/shopdb.h"
#include "data/dialougEnt.h"
#include "world/skyObjects.h"
#include "world/sky.h"
#include "save/SaveEntity.h"
#include "world/voxelChart.h"
#include "gameclasses/potion.h"
#include "combat/CombatStruct.h"
#include "port/held_frame.h"   // PORT (U39): a frame that draws nothing keeps the last picture

#define FILENAME "./src/game.cpp"

u8 initdb_flag;   // 1: load the databases on the next frame  // PORT: was extern (N64 data block). initial values from ROM 0xDBB30, filled at start-up (port/data_image.h)
u8 cleardb_flag;   // 1: free the databases at the end of this frame  // PORT: was extern (N64 data block). zero in the ROM too (0xDBB31)
u8 fadeOutCount;   // fade-outs in a row (three, then the fade stops)  // PORT: was extern (N64 data block). zero in the ROM too (0xDBB32)
u8 creditsStarting;   // 1: the credits still have to be set up  // PORT: was extern (N64 data block). initial values from ROM 0xDBB33, filled at start-up (port/data_image.h)
WidgetCredits* gCreditsWidget;  // PORT: was extern (N64 data block). zero in the ROM too (0xDBB34)

// Make all game databases and set up a new game's world and party.
void init_DBs(void) {
    N64Print::Init(&gGlobals.DebugQueue);
    init_sfx_struct(&gGlobals.SFXStruct);
    ALLOC(gSpellDBp, 122);
    ALLOC(gWeaponsDB, 123);
    ALLOC(gItemDBp, 124);
    ALLOC(gEntityDB, 125);
    ALLOC(gArmorDBp, 126);
    ALLOC(gChestDBp, 127);
    ALLOC(gShopDBP, 128);
    ALLOC(gDialogEntityDBp, 129);
    gSpellDBp->Init();
    gWeaponsDB->Init();
    gItemDBp->Init();
    gEntityDB->Init();
    gArmorDBp->Init();
    gChestDBp->Init();
    gShopDBP->Init();
    gDialogEntityDBp->Init();
    load_gamestateFunnel();
    Party* party;
    ALLOC(party, 144);
    PARTY = party;
    party->Init();
    SaveEntity::Init();
    party->AddMember(IDEntInd(Alaron));   // the party starts with Alaron alone
    party->Gold = 1;
    ALLOC(TerrainPointer, 156);
    World::init(TerrainPointer);
    Calendar start;   // the game starts in week 6, day 2, at noon
    STACK_PAD(start);
    start.season = 0;
    start.week = 6;
    start.day = 2;
    start.hour = 12;
    start.minute = 0;
    start.second = 0;
    World::SetTimeFromCalendar(TerrainPointer, &start);
    MINIMAP.Init();
    gGlobals.pause.screenshot = NULL;
    gGlobals.pause.screenshotTint.R = 255;
    gGlobals.pause.screenshotTint.G = 255;
    gGlobals.pause.screenshotTint.B = 255;
    gGlobals.pause.screenshotTint.A = 255;
    gGlobals.pause.cinematicReplay = 0;
    gGlobals.pause.isCombatPause = false;
    gGlobals.pause.pauseMenuSection = 0;
    gGlobals.pause.shopInv = NULL;
    gGlobals.pause.shopUnused = NULL;
    gGlobals.pause.shopSkills = NULL;
    gGlobals.pause.ShopSpells = NULL;
    Lensflare::Init();
    Skyobjects::Init();
    Clouds::Init();
    memset_voxelChart();
    load_potion_romstring();
}

// Free everything init_DBs made.
void clear_DBs(void) {
#define FREEDB(db, line) db->Free(); HFREE(db, line)
    N64Print::Free();
    sfx_struct_free(&gGlobals.SFXStruct);
    FREEDB(gDialogEntityDBp, 227);
    FREEDB(gShopDBP, 229);
    FREEDB(gChestDBp, 231);
    FREEDB(gArmorDBp, 233);
    FREEDB(gEntityDB, 235);
    FREEDB(gItemDBp, 237);
    FREEDB(gWeaponsDB, 239);
    FREEDB(gSpellDBp, 241);
    FREEDB(PARTY, 245);
    PARTY = NULL;
    FREE(TerrainPointer, 249);
    Lensflare::Free();
    Clouds::Free();
    Skyobjects::Free();
    clear_gamestatefunnel();
    SaveEntity::Free();
    MINIMAP.Free2();
    clear_potion_romstrings();
#undef FREEDB
}

// Start a new game: clear the player and game variables, load the databases
// and fade in.
void some_init_func(void) {
    CLEAR(&gGlobals.playerCharStruct);
    CLEAR(&gGlobals.gameVars);
    init_DBs();
    gGlobals.gameStateA = GameStateA_Initalize;
    gGlobals.combatBytes[2] = false;
    gGlobals.screenFadeMode = ScreenFade_In;
    gGlobals.screenFadeSpeed = 0.0;
    gGlobals.brightness = 0.0;
    gGlobals.brightness2 = 0.0;
    set_dialougprecallback(DialoguePreCallback);
    set_dialoug_func_b(DialogEvalCallback);
    set_dialoug_func_c(DialogCallbackC);
}

// Free the databases (called at the end of a game).
void passto_clear_dbs(void) { clear_DBs(); }

// One frame of the game. Returns 0 when the game is over, else 1.
u32 appState_1(Gfx** GG) {
    if (initdb_flag) {
        some_init_func();
        initdb_flag = false;
    }
    u32 running = true;
    FLOOR(gGlobals.delta, 1.0f);

    // move the screen fade one step
    switch (gGlobals.screenFadeMode) {
        case ScreenFade_In:
            gGlobals.brightness += gGlobals.screenFadeSpeed * gGlobals.delta;
            if (1.0f <= gGlobals.brightness) {
                gGlobals.brightness = 1.0f;
                gGlobals.screenFadeMode = ScreenFade_None;
            }
            break;
        case ScreenFade_Out:
            gGlobals.brightness -= gGlobals.screenFadeSpeed * gGlobals.delta;
            if (gGlobals.brightness <= 0.0f) {
                gGlobals.brightness = 0.0f;
                fadeOutCount++;
                if (fadeOutCount > 2) {
                    fadeOutCount = 0;
                    gGlobals.screenFadeMode = ScreenFade_None;
                }
            }
            break;
        case ScreenFade_3:   // fade in from a negative brightness (its size is used)
            gGlobals.brightness2 += gGlobals.screenFadeSpeed * gGlobals.delta;
            gGlobals.brightness = (0.0f < gGlobals.brightness2) ? gGlobals.brightness2 : -gGlobals.brightness2;
            if (1.0f <= gGlobals.brightness) {
                gGlobals.brightness = 1.0f;
                gGlobals.screenFadeMode = ScreenFade_None;
            }
            break;
        default:   // (the debug build crashes for an unknown mode)
            if (gGlobals.screenFadeMode != ScreenFade_None) gGlobals.screenFadeMode = ScreenFade_None;
    }
    fadeFloatMirror = gGlobals.brightness;
    gGlobals.gameVars.particleHead.gray = gGlobals.brightness;

    // run the current game state; it returns the next one
    // PORT (U39): a state's frame that draws nothing keeps the last picture, as on the N64 (port/held_frame.h)
    Gfx* portFrameStart = *GG;
    gPortStartDisplayEnd = NULL;
    switch (gGlobals.gameStateA) {
        case GameStateA_1:
        case GameStateA_9:
            gGlobals.gameStateA = Trek_GameState(GG);
            break;
        case GameStateA_Combat:
            gGlobals.gameStateA = Combat_GameState(GG);
            break;
        case GameStateA_5:
        case GameStateA_6:
        case GameStateA_7:
        case GameStateA_8:
            gGlobals.gameStateA = Pause_GameState(GG);
            break;
        case GameStateA_Pause:
            gGlobals.gameStateA = Pause_GameState(GG);
            if (gGlobals.gameStateA == GameStateA_Combat) break;
            if (gGlobals.gameStateA != GameStateA_1) break;
            gGlobals.gameStateA = GameStateA_Combat;   // back from a pause during combat
            gGlobals.combatBytes[0] = CombatState_16;
            break;
        case GameStateA_Dialog:
            gGlobals.gameStateA = Dialog_GameState(GG);
            break;
        case GameStateA_Cinematic:
            gGlobals.gameStateA = Cinematic::Tick(GG);
            break;
        case GameStateA_Initalize:
            gGlobals.gameStateA = gameStart(GG);
            break;
        case GameStateA_ContPak:
            gGlobals.gameStateA = ContPak_GameState(GG);
            break;
        case GameStateA_Credits:
            gGlobals.gameStateA = Credits_GameState(GG);
            break;
    }
    *GG = Port_KeepPictureIfEmpty(portFrameStart, *GG);   // PORT (U39)
    if (TerrainPointer) World::AddPlayTime(TerrainPointer, (u32)gGlobals.delta);
    if (gGlobals.gameStateA == GameStateA_0) {
        cleardb_flag = true;
        running = false;
    }
    if (cleardb_flag) {
        passto_clear_dbs();
        initdb_flag = true;
        cleardb_flag = false;
    }
    return running;
}

// The end credits. Returns the next game state.
u8 Credits_GameState(Gfx** GG) {
    u8 next = GameStateA_Credits;
    ControllerFull* input;

    if (creditsStarting) {
        // first fade the screen out, then start the credits
        if ((0.0 < gGlobals.brightness) && (gGlobals.screenFadeMode == ScreenFade_None)) {
            gGlobals.screenFadeMode = ScreenFade_Out;
            return GameStateA_Credits;
        }
        gGlobals.screenFadeMode = ScreenFade_In;
        gCreditsWidget = new WidgetCredits();
        WHANDLE->AddWidget(gCreditsWidget);
        creditsStarting = false;
    }
    if (gCreditsWidget == NULL) return GameStateA_Credits;

    u32 delta = 0;
    while (Controller::GetInput((controller_aidyn**)&input, 0)) {
        WHANDLE->Control(input);
        delta++;
    }
    DeltaCap(delta);
    gGlobals.delta = delta;
    *GG = DrawRectangle(*GG, FULL_SCREENSPACE, 0, 0, 0, 0);
    *GG = Graphics::StartDisplay(*GG, FULL_SCREENSPACE);
    *GG = tick_and_render_widgets(*GG);
    if (gCreditsWidget->creditState == 4) {   // the credits are over
        gCreditsWidget->SetState(WidgetS_Closing);
        creditsStarting = true;
        switch (gGlobals.pause.creditsByte) {
            case 0: next = GameStateA_Initalize; break;   // back to the title screen
            case 1: next = GameStateA_9; break;           // back into the game
            case 2:                                       // the end of the game
            default: next = GameStateA_0; break;
        }
        gCreditsWidget = NULL;
    }
    return next;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/game_Game.inc"
