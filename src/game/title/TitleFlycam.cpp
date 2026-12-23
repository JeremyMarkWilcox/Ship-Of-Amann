// =============================================================================
// Game flow: the title screen game state and its flying camera
//
// Behind the title menu the game flies the camera through one of six scenes
// (a "flycam" animation over a real map), fading out and on to the next scene
// at the end. This file runs that game state: it opens the title menu, reads
// the controller, draws the sky, the flycam scene and the menu, and starts a
// new or loaded game when the player chooses one.
//
// Used by: the game state machine (gameStart is the title screen's state).
//
// ROM: 0x558A0-0x56330 (Rev 1); yaml name "titleFlycam"
// =============================================================================
// BUILD: titleFlycam 558a0

#include "globals.h"
#include "game/game.h"
#include "engine/graphics.h"
#include "world/ZoneEngine.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "world/world.h"
#include "port/enhance.h"   // PORT (N10)
#include "world/MiniMap.h"   // PORT FIX: a new game's maps (set_title_screen)

// PORT: declared before use (defined below)
void start_intermediate_game();

// Globals of this file (their data is still in the ROM's data block):
u8 flycam_flag;   // the current scene is ending: go to the next one  // PORT: was extern (N64 data block). zero in the ROM too (0xE1610)
Borg6Header* gFlycamBorg6P;   // the flycam animation  // PORT: was extern (N64 data block). zero in the ROM too (0xE1614)
SceneData* gFlycamSceneP;   // the flycam scene  // PORT: was extern (N64 data block). zero in the ROM too (0xE1618)
// The six flycam scenes and their maps. written this way to match the original: flycam_func reads the
// map numbers as halfwords of a 10-halfword row (rows[i][7] = entries[i].Deimos, [9] = Phobos,
// [3] = a, [5] = b), which makes GCC add the table address before the index.
union FlycamTable {
    Flycam_entry entries[6];
    u16 rows[6][10];
};
FlycamTable gFlycamSequences;  // PORT: was extern (N64 data block). initial values from ROM 0xE161C, filled at start-up (port/data_image.h) (no Rev 1 address known yet)
u16 flycam_counter;   // the current flycam scene  // PORT: was extern (N64 data block). no Rev 1 address known; zero assumed (bss), check in A3
u8 titleSceen_load_flag;   // open the title menu on the next frame  // PORT: was extern (N64 data block). initial values from ROM 0xE1696, filled at start-up (port/data_image.h)
u8 some_gamestart_flag;   // a game was chosen: leave the title screen  // PORT: was extern (N64 data block). zero in the ROM too (0xE1697)

// Number of flycam scenes, and the one that needs the Expansion Pak (the desert).
#define FLYCAM_COUNT 6
#define FLYCAM_EXPPAK_ONLY 4

// Load the current flycam scene (the next one if the last has ended) and its map.
void flycam_func() {
    GlobalsSub* vars = &gGlobals.gameVars;
    if (flycam_flag) {
        flycam_counter = (flycam_counter + 1) % FLYCAM_COUNT;
        // without the Expansion Pak, skip the desert scene
        if (flycam_counter == FLYCAM_EXPPAK_ONLY && !gExpPakFlag) flycam_counter++;
    }
    vars->mapDatA = 0;
    vars->mapDatC = 0;
    // PORT: the named fields (rows[i][7] etc. was the same halfword on the big-endian N64; on PC the table is
    // filled through entries, so the 16-bit row view and the fields no longer alias the same way).
    vars->mapShort1 = gFlycamSequences.entries[flycam_counter].Deimos;   // was rows[i][7]
    vars->mapShort2 = gFlycamSequences.entries[flycam_counter].Phobos;   // was rows[i][9]
    vars->flycamDat.shortC = gFlycamSequences.entries[flycam_counter].a; // was rows[i][3]
    vars->flycamDat.ShortD = gFlycamSequences.entries[flycam_counter].b; // was rows[i][5]
    vars->mapDatB = -1;
    vars->playerPos2d.x = 0.0;
    vars->playerPos2d.y = 0.0;
    InitZoneEngine(GameMode_Title, 0);
    gGlobals.brightness = 0.0;
    gGlobals.screenFadeMode = ScreenFade_In;
    gGlobals.screenFadeSpeed = 2.0f / 30;
    gFlycamBorg6P = loadBorg6(gFlycamSequences.entries[flycam_counter].borg6);
    gFlycamSceneP = BorgAnimLoadScene(gFlycamBorg6P->dat->borg5);
    Scene_SetBorg6(gFlycamSceneP, gFlycamBorg6P);
    Scene::SetFlag10(gFlycamSceneP);
}

// Open the title screen: the title menu and the first flycam scene.
// PORT FIX: the maps' explored rooms live in the game's own tables, which only a load sets: a new game begun after another
// one (the title reached from a game: the credits, a lost battle) started with the last game's rooms explored. The tables as
// the program's start left them are kept the first time the title opens, and put back for a new game.
static u8 sPortFreshMinimap[64];
static bool sPortFreshMinimapKept = false;

void set_title_screen() {
    if (!sPortFreshMinimapKept) {
        MiniMap_Save(sPortFreshMinimap);
        sPortFreshMinimapKept = true;
    }
    Controller::GetDelay(0);
    flycam_flag = false;
    gGlobals.delta = 0.0;
    gGlobals.title.gameStartOption = 0;
    if (gGlobals.title.titleScreen == NULL) gGlobals.title.titleScreen = new IntroMenu();
    WHANDLE->AddWidget(gGlobals.title.titleScreen);
    flycam_func();
}

// Play and draw the flycam scene for one frame; fade to the next scene at its end.
Gfx* RenderFlycam(Gfx* gfx) {
    GlobalsSub* vars = &gGlobals.gameVars;
    vec3f pos;
    STACK_PAD(pos);
    vec3f aim;
    STACK_PAD(aim);
    vec3f rotZ;
    STACK_PAD(rotZ);
    if (gFlycamSceneP) {
        Scene::SetSpeed(gFlycamSceneP, (s32)gGlobals.delta);
        Scene::Tick(gFlycamSceneP);
        if (!flycam_flag &&
            gFlycamSceneP->aniTime >= (gFlycamSceneP->borg6->dat->aniLength - 100.0) - gGlobals.delta &&
            gGlobals.brightness == 1.0) {
            // near the end of the animation: fade out
            flycam_flag = true;
            gGlobals.screenFadeMode = ScreenFade_Out;
            gGlobals.screenFadeSpeed = 0.01f;
        } else if (gGlobals.screenFadeMode == ScreenFade_None && gGlobals.brightness == 0.0f) {
            // faded out: free the scene
            FlyCamClear();
            return gfx;
        }
        Scene::GetRotate(gFlycamSceneP, &pos, &aim, &rotZ);
        Flycam_UpdateCamera(&vars->flycamDat, &vars->camera, &pos, &aim);
        if (ShouldFreeZoneEngine()) {
            FreeZoneEngineMemory();
            no_TP_vec3 = 1;
            loadGameBorgScenes(gGlobals.gameVars.mapShort1, gGlobals.gameVars.mapShort2);
        } else {
            handleZoneEngineFrame(&gfx, (s32)gGlobals.delta, NULL);
        }
        if (gGlobals.screenFadeMode == ScreenFade_None && gGlobals.brightness == 1.0f) flycam_flag = false;
    } else {
        // between scenes: load the next one once the old one is freed
        if (gGlobals.QueueA.items == 0 && gGlobals.brightness == 0.0f) {
            flycam_func();
            gGlobals.screenFadeMode = ScreenFade_In;
            gGlobals.screenFadeSpeed = 0.01f;
        }
    }
    return gfx;
}

// The title screen's game state: one frame. Returns the next game state.
u8 gameStart(Gfx** gg) {
    TitleVars* title = &gGlobals.title;
    u8 nextState = gGlobals.gameStateA;
    Gfx* gfx = *gg;
    WeatherTemp weather;
    STACK_PAD(weather);
    vec3f origin;
    STACK_PAD(origin);
    vec3f* listener;
    if (titleSceen_load_flag) {
        set_title_screen();
        titleSceen_load_flag = false;
    }
    TitleScreenInput();
    gfx = Sky::RenderSky(gfx, gGlobals.delta);
    gfx = Graphics::StartDisplay(gfx, FULL_SCREENSPACE);
    if (gGlobals.gameVars.gamemodeType == GameMode_Title) {
        // clear weather
        weather.precip = PRECIP_CLEAR;
        weather.PrecipScale = 0.0;
        weather.FogFloat = 0.0;
        weather.ThunderFloat = 0.0;
        World::SetWithWeatherTemp(TerrainPointer, &weather);
    }
    // draw the scene and the menu (until the screen has faded out for the chosen game)
    if (title->gameStartOption == 0 || (title->gameStartOption == 1 && 0.0f < gGlobals.brightness) ||
        (title->gameStartOption == 2 && gGlobals.screenFadeMode != ScreenFade_None)) {
        gfx = RenderFlycam(gfx);
        if (flycam_flag) fadeFloatMirror = 1.0f;
        RSPFUNC6(gfx);
        for (u32 i = 0; i < (u32)gGlobals.delta; i++) WHANDLE->Tick(1);
        gfx = WHANDLE->Render(gfx, FULL_SCREENSPACE);
        gfx = N64Print::Draw(gfx, 1);
    }
    switch (title->gameStartOption) {
        case 0:
            break;
        case 1:
            // new game: once faded out, play the opening cinematic
            if (gGlobals.brightness == 0.0f) {
                some_gamestart_flag = true;
                nextState = GameStateA_Cinematic;
                Cinematic::Load(Cinematic_opening, CSwitch_WorldMap, GameStateA_1);
            }
            break;
        case 2:
            // start a game (or a loaded one): once faded out, go to the game
            if (gGlobals.screenFadeMode == ScreenFade_None) {
                some_gamestart_flag = true;
                nextState = GameStateA_1;
            }
            break;
    }
    listener = &origin;
    origin.x = origin.y = origin.z = 0.0f;
    if (gPlayer) listener = &gPlayer->collision.pos;
    if (gGlobals.titleSplashVars.introMusic) {
        DCM::Start(gGlobals.titleSplashVars.introMusicDatA, gGlobals.titleSplashVars.introMusicDatB,
                   gGlobals.VolBGM * 255.0f);
    }
    Gsprintf("ProcessAudioBubbles - Intro menu handler\n");
    ProcessAudioBubbles(&gGlobals.SFXStruct, listener, 1);
    if (some_gamestart_flag) {
        start_intermediate_game();
        some_gamestart_flag = false;
        titleSceen_load_flag = true;
    }
    *gg = gfx;
    return nextState;
}

// Send all waiting controller input to the menus, and act on a choice in the title menu.
void TitleScreenInput() {
    TitleVars* title = &gGlobals.title;
    ControllerFull* input;
    u16 frames = 0;
    while (Controller::GetInput((controller_aidyn**)&input, 0)) {
        frames++;
        BaseWidget* w = WHANDLE->Control(input);
        if (w == NULL) continue;
        IntroMenuSub* sub = (IntroMenuSub*)gGlobals.title.titleScreen->substruct;
        if (freeWidgetFunc) {
            freeWidgetFunc(w);
            continue;
        }
        switch (sub->menuState) {
            case IntroM_NewGame:
                Port_EnhanceNewGame();   // PORT (N10): this game's settings from the title's new-game choices
                Port_FirmPlacesForget();   // PORT FIX: (PlayerData.h)
                if (sPortFreshMinimapKept) MiniMap_Load(sPortFreshMinimap);   // PORT FIX: no rooms of the last game (above)
                gGlobals.screenFadeMode = ScreenFade_Out;
                title->gameStartOption = 1;
                gGlobals.screenFadeSpeed = 0.05f;
                break;
            case IntroM_StartGame:
                gGlobals.screenFadeMode = ScreenFade_Out;
                title->gameStartOption = 2;
                gGlobals.screenFadeSpeed = 0.05f;
                break;
            case IntroM_State10:
                break;
            case IntroM_LoadGame:
                title->titleScreen->ShowContPakMenu();
                break;
            case IntroM_Autosaves:   // PORT (O2)
                title->titleScreen->ShowContPakMenu(true);
        }
    }
    gGlobals.delta = frames;
}

// Free the flycam scene and its map.
void FlyCamClear() {
    FreeZoneEngine(0);
    clear_sfx_entries(&gGlobals.SFXStruct, 1);
    unlinkBorg6(gFlycamBorg6P);
    FREEQSCENE(gFlycamSceneP);
    FREEQB6(gFlycamBorg6P);
}

// Leave the title screen: close the menu and the flycam, and set the starting map.
void start_intermediate_game() {
    TitleVars* title = &gGlobals.title;
    u8 state = IntroM_StartGame;
    if (title->titleScreen) {
        state = ((IntroMenuSub*)gGlobals.title.titleScreen->substruct)->menuState;
        WHANDLE->FreeWidget(title->titleScreen);
        FREEQW(title->titleScreen);
        title->titleScreen = NULL;
    }
    FlyCamClear();
    if (state == IntroM_IntermediateGame) {
        // (debug "intermediate game": start in Erromon)
        gGlobals.gameVars.mapDatA = 0;
        gGlobals.gameVars.mapDatB = 10;
        gGlobals.gameVars.mapDatC = 0;
    } else {
        gGlobals.gameVars.mapDatA = 0;
        gGlobals.gameVars.mapDatB = 0;
        gGlobals.gameVars.mapDatC = 0;
        gGlobals.gameVars.MapFloatDatEntry.mapDatB = -1;
    }
    gGlobals.playerCharStruct.player_form = BORG7_Alaron;
    gGlobals.playerCharStruct.collisionRadius = 0.5f;
    DCM::Remove(gGlobals.titleSplashVars.introMusicDatA, gGlobals.titleSplashVars.introMusicDatB);
    FREEQB12(gGlobals.titleSplashVars.introMusic);
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/game_title_TitleFlycam.inc"
