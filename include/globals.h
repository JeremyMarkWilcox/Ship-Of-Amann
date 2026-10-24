// gGlobals, the big block of game-wide state (game mode, splash, pause, title, scene, combat and more), and the headers most files need.
// Code: src/game/Globals.cpp, src/ui/WidgetTick.cpp

#pragma once

#include "game/title/titleScreen.h"
#include "world/wander.h"
#include "engine/camera/Camera.h"
#include "world/MiniMap.h"
#include "gameclasses/party.h"
#include "lib/stringN64.h"
#include "engine/randClass.h"
#include "debug/N64Print.h"
#include "gameclasses/GenericInventory.h"
#include "gameclasses/PlayerData.h"
#include "borg/n64Borg.h"
#include "world/world.h"
#include "world/sky.h"
#include "audio/SFX.h"
#include "ui/portraits.h"
#include "ui/sundial.h"
#include "game/commonstrings.h"
#include "ui/widgets/handler.h"
#include "engine/graphics.h"
#include "gameclasses/spells.h"
#include "world/weather.h"
#include "dialogue/cinematics.h"
#include "dialogue/dialoug.h"
#include "ui/widgets/PauseWidget.h"
#include "ui/widgets/WidgetBarter.h"
#include "world/ZoneEngine.h"
#include "combat/encounterDat.h"
#include "data/itemDB.h"
#include "debug.h"

#include "engine/crash.h"
#include "engine/heapN64.h"
#include "engine/romcopy.h"
#include "game/eventFlag.h"

extern void*romMain; //start of code
extern void*clear_end;//end of .bss

//used in measuring size of initial(only) segment code
#define CODESIZE ((u32)((uintptr_t)&clear_end - (uintptr_t)&romMain) + 0x400)  // in bytes (PORT: the difference through uintptr_t)

enum GameModeType{
    GameMode_Trek, //roaming the world
    GameMode_Combat, //in-battle
    GameMode_Title //attract mode/flycam
};

struct GlobalsSub { /* 0x800e6988 in Debug version*/
    ZoneDat ZoneDatMtx[3][3];
    Borg9Data *borg9DatPointer;
    EnvProp *EnvProps;
    collisionTypeA *zoneEnginePtr1;
    SpeedProperty *zoneEnginePtr2;
    u16 zoneEngineInit;
    Camera_struct camera;
    vec3f *camPtrArray[16];
    s16 camPtrArraySize; // signed: Camera::AddPosToList sign-extends it as an index
    s16 mapShort1;
    s16 mapShort2;
    s16 mapShort1Copy;
    s16 mapShort2Copy;
    vec2f mapCellSize; //size of each map chunk.
    vec2f playerPos2d;
    u16 mapDatA;
    s16 mapDatB; //-1: none
    s16 mapDatC; //-1: none
    WeatherStruct weather;
    PlayerHandler playerHandler; // was "PlayerHandler PlayerHandler": a field may not share its type's name in old C++
    ParticleHeadStruct particleHead;
    u8 unk718[128]; //unused?
    DynamicLightHead DynamicLights;
    voxelObject *teleVox;
    vec3f *tpVec3;
    mapFloatDat MapFloatDatEntry;
    Borg12Header *BGM;
    s32 BGMID;
    u8 BGMIndex;
    s16 Borg12Next; // music to play next (signed: the ROM reads it with lh, and > 0 starts it)
    s16 Borg12Next2;
    u16 gamemodeType;
    flycamStruct flycamDat; //used for title screen flycam
    mapFloatDat MapFloatDats[15];
    u16 mapDatFloatInd;
    u16 combatFlee;
    s16 savePosTimer; //every 2 seconds, try to save player position
    u8 unk1212[6];
};

struct SplashVars{
    u32 flag;
    Borg12Header *introMusic;
    u32 introMusicDatA;
    u32 introMusicDatB;
    u8 state;
    Borg8Header *thqBorg8;
    Borg8Header *h20Borg8;
    u8 align2c[8];
    u32 timer;
    u8 UnkA; /* written, never read */
    u16 UnkB; /* written, never read */
    u16 UnkC; /* written, never read */
    u16 UnkD; /* written, never read */
};

enum ScreenFadeType{
    ScreenFade_None,
    ScreenFade_Out,
    ScreenFade_In,
    ScreenFade_3
};

enum GameStateA{
    GameStateA_0,
    GameStateA_1,
    GameStateA_Combat,
    GameStateA_Pause,
    GameStateA_4, //unknown/unused?
    GameStateA_5, //trainer state?
    GameStateA_6,
    GameStateA_7, //shopping state?
    GameStateA_8,
    GameStateA_9,
    GameStateA_GSM,//"GameStateMod" state
    GameStateA_11,
    GameStateA_Dialog,
    GameStateA_13,
    GameStateA_Cinematic,
    GameStateA_Initalize,
    GameStateA_16, //unknown/unused?
    GameStateA_ContPak,
    GameStateA_18, //unknown/unused?
    GameStateA_Credits
};

// The pause menu's and the shops' globals (gGlobals.pause, from 0x14C8 in Rev 1). The game
// reads them through a pointer to this block (the ROM keeps its address in one register),
// so it was one struct.
struct PauseVars {
    u8 pauseMenuState; //uses "PauseMenuState" enum
    BaseWidget *barterMenu;
    PauseWidget *BigAssMenu; /* Hey, that's what the devs called it */
    u8 cinematicReplay;
    u8 pauseMenuSection;
    u16 BackgroundTypeCopy;
    Borg8Header *screenshot;
    Color32 screenshotTint;
    s16 scrollLocation[2];
    SpellBook *ShopSpells;
    void* shopUnused; //a trainer for stats or Rituals?
    CharSkills *shopSkills;
    GenericInventory *shopInv;
    ItemID Shopkeep;
    u16 unk14f2;
    u32 moneypile;
    u8 creditsByte; //1= from menu, 2=from end of game.
    u32 isCombatPause;
};

// The title screen's globals (gGlobals.title, from 0x1504 in Rev 1), one struct for the same reason.
struct TitleVars {
    u8 gameStartOption;
    IntroMenu *titleScreen;
    u32 unk1508; /* unused? */
};

// Dialogue, cinematics, the party, the font, the widgets and the script camera
// (gGlobals.scene, 0x15C0-0x1628 in Rev 1). Like PauseVars, the game reads several of
// these through one pointer to this block, so it was one struct.
struct SceneVars {
    u8 unk15c0;
    DialougeClass *diaClass;
    u32 unk15c8;
    CinematicStruct cinematic;
    Party *party;
    u8 ResolutionSelect;
    FontStruct *font;
    WidgetHandler *widgetHandler;
    ScriptCamera_struct scriptcamera;
};

struct GlobalsAidyn { /* Globals structure of Aidyn Chronicles*/
    Random rngSeed; /* used for most rand funcs */
    int appstate;
    u32 ticker;
    float delta; //defined as (x/60) second, 1>=x<=6
    SplashVars titleSplashVars;
    u8 gameStateA;
    u8 align41[15];
    WanderManager wander;
    player_char_struct playerCharStruct;
    GlobalsSub gameVars;
    SFX_Struct SFXStruct;
    u8 combatBytes[4];
    EncounterDat encounterDat; // was "EncounterDat EncounterDat" (same reason)
    playerData *combatActors[14];
    vec3f combatCursorPos;
    u8 ShadowIndex;   // 0xFF: no Shadow in this fight (read with lbu)
    u8 AlaronIndex;   // 0xFF: no Alaron in this fight (stored as 0xFF)
    u8 GoblinHitTally; //counts ambush hits Alaron can take before KO
    u32 expGained;
    u32 combatByteMirror;
    SkyStruct sky;
    vec3f SunPos;
    u8 unk14a4[8];
    vec3f MoonPos;
    u8 unk14b8[8];
    Borg8Header *portraitBorder;
    PauseVars pause;
    TitleVars title;
    MiniMap minimap;
    SceneVars scene;
    QueueStructA QueueA;
    QueueStructB QueueB;
    u8 appstateBool; // 0x2030 in the ROM (appProc_init), right after QueueB
    u16 unk0x202a;
    u32 lensFlareBool;
    u8 DebugStatDisplay;
    u32 maptally;
    float brightness;
    float brightness2;
    float screenFadeSpeed;
    u16 screenFadeMode; //uses "ScreenFadeType"
    u16 unk0x204a;
    char** CommonStrings;
    u8 goblinAmbush; //set true if combat enconter is goblin ambush at start
    float VolSFX;
    float VolBGM;
    float cloudsFloat;
    N64PrintStruct DebugQueue;
    char text[0x200]; //text buffer used for sprintf's.
};

//state indecies used by gGlobals.combatBytes[0:1] 
enum CombatStates{
  CombatState_0,
  CombatState_1, //just render scene
  CombatState_2,
  CombatState_3,
  CombatState_4,
  CombatState_5,
  CombatState_6,
  CombatState_7,
  CombatState_8,
  CombatState_9,
  CombatState_10,
  CombatState_11,
  CombatState_12, //calculate loot pool
  CombatState_13, //Start Game Over sequence or wake up in Oriana's hut if Goblin Ambush.
  CombatState_14, //open pause menu
  CombatState_15,
  CombatState_16,
  CombatState_17, //Alaron merging with Shadow
  CombatState_18,
  CombatState_19,
  CombatState_20, //party fleeing
  CombatState_21, //playing game over scene
  CombatState_22, //magic and skills menu opened
  CombatState_23, //potion and item magic menu opened.
  CombatState_24,
  CombatState_25,
  CombatState_26,
  CombatState_27, //pause menu open
  CombatState_28, //wait 120 ticks after Goblin Ambush KO before going to state 14
  CombatState_29,
  CombatState_30,
  CombatState_31, //Combat initalized
};

extern void(*freeWidgetFunc)(BaseWidget*);
extern BaseWidget* gPopupWidget; // the one popup on top of the map: the combat GUI menu in combat, the healing result box outside


extern u16 gDebugFlag;


extern u16 gExpPakFlag; //set when OsMemSize>4MB.
extern GlobalsAidyn gGlobals;

extern OSMesg* gPIManagerMessages; // the PI manager's 8 messages (was PTR_800e8f30)
extern void* osSched_stack;
extern u64 gInitThreadStack[];
extern OSThread gInitThread;
extern OSSched gSched;
extern OSMesgQueue gPIManagerQueue;
extern void* appStack_mirror;
extern u16 doubleGlobalTickerFlag;

#define APPSTACKSIZE 6162
#define APPSTACKMASK 0x12345678

//shorthand for RNG funcs.
#undef RAND // PORT: libultraship's gu.h has its own RAND(x); the game's code means this one
#define RAND gGlobals.rngSeed
//many sprintfs use "gGlobals.text" as the buffer.
// PORT: standard variadic macro (was GNU-style "fmt, args..."; the format is the first argument)
#define Gsprintf(...)  sprintf(gGlobals.text, __VA_ARGS__)
//many strings are called from the CommonStrings field, likely for localization purposes.
#define Cstring(name) gGlobals.CommonStrings[COMMONSTRING_##name]

#define PLAYSFX(b12,pan,vol,timer,time) PlayAudioSound(&gGlobals.SFXStruct,b12,pan,vol,timer,time)

void appInit(OSSched *sched,u8 pri,u8 id);

void set_memUsedMirror(void);
s32 Ofunc_get_MemUsed_difference(void);
s32 Ofunc_get_MemUsed_difference_2(void);
u32 rand_range(u32 A,u32 B);
u16 RollD(u8 dice,u8 sides);
u32 gSkillCheck(s16 value);
void get_battle_terrain(EncounterDat *encounter);
void battle_setup_func(voxelObject *obj, u16 flag, u16 index);
void load_camp_ambush(void);
u8 AppendText(char *str1,char *str2,u8 len); // u8: callers don't mask the result

Gfx* tick_and_render_widgets(Gfx* g);