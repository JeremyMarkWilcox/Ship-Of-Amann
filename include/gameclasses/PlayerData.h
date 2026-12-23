// playerData, an actor in the world (position, animation, sounds, movement), and the actor functions.
// Code: src/world/Actor.cpp, src/world/ActorMove.cpp, src/audio/AudioKey.cpp

#pragma once

#include "gameclasses/itemID.h"
#include "borg/n64Borg.h"
#include "engine/PlaneObj.h"
#include "engine/collision/collide.h"
#include "engine/Controller.h"
#include "borg/SceneData.h"
#include "engine/camera/Camera.h"
class BaseWidget;
class WidgetMenu;

#define PLAYER_ABS_MAXPLAYERS 40

typedef enum PLAYERDATA_Flags {
    ACTOR_ISPLAYER=1,
    ACTOR_2=2,
    ACTOR_4=4, //Combat movement position has ben set?
    ACTOR_WALKONLY=8,
    ACTOR_CANMOVE=0x10,
    ACTOR_CANROTATE=0x20,
    ACTOR_40=0x40, //set/unset, not Read?
    ACTOR_80=0x80, //unused?
    ACTOR_100=0x100, //actor is "dying?"
    ACTOR_200=0x200, //set in combatEnt_setup(), not read?
    ACTOR_400=0x400, //skip player processing?
    ACTOR_800=0x800, //adds position to list in ProcessPlayers()?
    ACTOR_1000=0x1000, //something with movement?
    ACTOR_2000=0x2000, //visibility?
    ACTOR_4000=0x4000 //unused?
} PLAYERDATA_Flags;


struct attachmentNode {
    u32 borg5;
    SceneData *sceneDat;
    u16 index;
    u8 align[2];
};
struct DCMSub2 {
    Borg12Header *borg12;
    s32 index;
    u8 id;
};
struct audiokeyEntryA{
    u16 footsteps; // which footstep sounds (0: none; 1, 2: quieter ground sounds; 3, 4: other lists)
    u16 count;     // how many of its sound keys follow in audiokey_struct.c
    u16 first;     // index of its first sound key in audiokey_struct.c
    u16 unk6;
};

struct audioKeyEntryB {
    u16 frame; // when in the animation it plays, as a fraction of 65500
    u8 id1;
    u8 arrLen;
    u8 arr[4];
};

struct MoveQueueEntry {
    vec2f pos2d;
    float rad;
    u16 active; // unsigned: the ROM loads active/flag with lhu
    u16 flag; // set: walk there
};
//enums for different animation states
enum AniTypes{
    AniType_0,
    AniType_1,
    AniType_Walk,
    AniType_Run,
    AniType_4, //speaking motion?
    AniType_GetBuff,
    AniType_6,
    AniType_Hit,
    AniType_8,
    AniType_Dying,
    AniType_10,
    AniType_11,
    AniType_Atk3,
    AniType_Atk2,
    AniType_Atk5,
    AniType_Atk4,
    AniType_Atk0,
    AniType_Atk1,
    AniType_Atk6,
    AniType_19,
    AniType_20,
    AniType_21,
    AniType_22,
    AniType_23,
    AniType_24,
    AniType_Sneak,
};
//Main actor struct for entites moving in world
struct playerData {
    s16 ID; // signed: the ROM compares IDs with lh
    s16 state;
    Borg7Header *borg7P;
    SceneData *SceneDat;
    u32 borg7;
    u32 nextBorg7; //unused(?) in final game if !=-1, changes Borg7 of object next tick
    s16 ani_type;
    s16 startAniType; // ani_type when the animation started (picks its audio keys); signed: lh
    s16 lastAniType;         // ani_type of the last animation that finished or reached its hit frame
    s16 finishedAniType;     // ani_type of the last animation that played to the end (signed: lh)
    s16 prevFinishedAniType; // the one before it
    u16 flags;
    vec2f facing;
    vec2f facingMirror;
    float scale;
    float scaleRad;
    float combatRadius;
    vec3f vec3_0x3c;
    vec3f vec3_0x48;
    float scaleTo; // the scale it is growing or shrinking to
    float targetScale;
    float scaleChange;
    u16 canScale; //unused in finel game - determines if scale should animate
    u8 unk62[2];//align bytes(?)
    collisionSphere collision;
    vec3f positionMirror;
    EnvProp envprop;
    collisionTypeA colTypeA;
    SpeedProperty colTypeB;
    u16 Ground_type;
    u16 Ground_Type_New;
    s16 index; //index in gGlobals.gameVars.PlayerHandler.combatActors[]
    u8 unk106[2];//align bytes(?)
    float nearestDist; // the smallest overlap distance to another actor found this frame
    float voxelReach; /* 100f default */
    vec3f voxelCoords;
    ControllerFull controller;
    u32 buttonMask;
    MoveQueueEntry moveQueue[16];
    u16 moveQueueIndex; // unsigned: the ROM loads it with lhu
    u16 moveQueueIndex2;
    float aiDestDist;
    s16 aiTravelTime;
    u8 aiTicks;  // PORT: ticks in the three that Actor::MoveTo is counting (two unused bytes on the N64)
    u8 aiCloser; // PORT: it got closer in one of them
    vec2f aiDest;
    float wanderRadius;
    vec2f faceTarget; // turns until it faces this direction
    vec3f combat_vec3;
    float combatMoveSpeed;
    u32 unk284; /* unused? */
    PlaneObj shadowObj;
    u8 unused518[496];
    s16 deathTimer;
    u8 combatAlly;
    u8 isAlaron; //set if Alaron's model
    u8 shadowAlpha; //used for alpha
    u8 zoneDatByte;
    u8 petrified; //affected by petrify magic
    u8 unk0x70f; //align byte?
    DCMSub2 dcmDat[2];
    u16 dcmDatIndex; // unsigned: the ROM wraps it with an unsigned % 2
    u16 movement_;
    u16 spellUsed;
    u8 unk72e[2];//align bytes(?)
    attachmentNode attachmentNodes[3];
    u16 rangerWarrior; //set during AllocWanderer() based on enemy max size and party's ranger/warrior skill, but otherwise unused.
    ItemID ent_ID;
    u16 Ent_index;
    float tintScale;
    float tintScaleMod;
    vec3f CombatTint; /* tint by combat effect */
    vec3f skyTint; /* tint from environmental light */
    u8 isDying; //if dying animation is queued.
    u8 unk77d[3];//align bytes(?)
};

struct audiokey_struct {
    audiokeyEntryA* a;
    audioKeyEntryB* b;
    u16* c;
    u16 aLen,bLen,cLen; //lengths of entries. unused.
    u16 unk[3];//0, unused.
    audiokeyEntryA d[220];
    audioKeyEntryB e[276];
    u16 f[560];
    u8 unk2[8];//0, unused
};

struct PlayerHandler {
    s16 max_player;
    u16 initFlag;
    Camera_struct *camera; //set to &gGlobals.gameVars.camera
    s16 cameraFocus;
    playerData *combatActors;
    s16 freeSlots[PLAYER_ABS_MAXPLAYERS]; // stack of free combatActors slots (AllocPlayer pops, FreePlayer pushes)
    s16 playerCount;
    u16 counter;
    float shadowDist;
    float float_0x68;
    Borg1Header *shadowTexture;
    Borg1Header * shadowTexture2; // only freed here; older versions had an IA8 32x32 bordered circle
    audiokey_struct *audiokey;
};

//shorthand for player handler object
#define PHANDLE gGlobals.gameVars.playerHandler

enum GameStateB{
    GameStateB_0,//set gameStateA to 0
    GameStateB_1, //unknown/unused?
    GameStateB_2, //set to combat state
    GameStateB_3,
    GameStateB_4, //set when changing appearance or TP'ing
    GameStateB_5, //trainer state?
    GameStateB_6, //check but not set(?). Ritual state?
    GameStateB_7, //shop/loot state?
    GameStateB_8,
    GameStateB_9, //"GamrStateMod" state
    GameStateB_10,
    GameStateB_11,
    GameStateB_12,
    GameStateB_13,
    GameStateB_14,
    GameStateB_15,
    GameStateB_16, //controller pak state?
    GameStateB_17, //camping
    GameStateB_18, //open help menu
    GameStateB_19, //start loot menu.
    GameStateB_20, //unknown/unused?
    GameStateB_21, //unknown/unused
    GameStateB_22, //wait to start cinematic
    GameStateB_23, //start cinematic
    GameStateB_24, //unknown/unused?
    GameStateB_25 //start credits
};

struct player_char_struct {
    playerData *playerDat;
    u32 player_form;
    float collisionRadius;
    s16 show_portaits; // (signed: draw_hud_elements reads it with lh)
    s16 mapLoadBool; // (signed: initGameTrek reads it with lh)
    s16 trekStarted; // set when the trek starts; re-entering then begins from black. Cleared to load another map. (signed: lh)
    u8 unk0x12;
    u8 unk0x13;
    WidgetMenu *smallerDebugWindow;
    WidgetMenu *debugMenuTP;
    WidgetMenu *debugMenuActor;
    void* debugMenuUnused0;
    WidgetMenu *debugMenuEnemy;
    WidgetMenu *debugMenuArena;
    void* debugMenuUnused1;
    BaseWidget *text_window;
    u8 gameStateB;
    u8 unk0x35;
    ItemID current_shopkeep;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Actor {
    static u8 IsFlyingModel(playerData* p);
    static void GetPosOnLoadedMap(playerData* p, vec3f* out);
    static void AddPosOnLoadedMap(u8 cell, vec2f *pos);
    static void SubPosOnLoadedMap(u8 cell, vec3f *pos);
    static u8 CheckCollision(playerData *p, float height, s16 nearHeight, u16 attempt);
    static void Init(playerData *p, s16 id);
    static Gfx* CalculateShadow(playerData *p, Gfx *g, float lift, u8 alpha);
    static playerData * AllocPlayer(float radius,float x,float y,float z,u32 borg7);
    static void FreePlayer(playerData *);
    static void remove_flagged_playerdata(void);
    static void ChangeAppearance(playerData *p, u32 newBorg7);
    static void FreePlayerActor(playerData *p);
    static void SetFlag(playerData *p, u16 flags);
    static void UnsetFlag(playerData *p, u16 flags);
    static void DeathFlag(playerData *p);
    static void EmptyHands(playerData *p);
    static void Move(playerData *p, controller_aidyn *controller);
    static void MemsetController(ControllerFull *controller);
    static void ClearInput(playerData *p);
    static void setMoveBasedOnCamera(vec2f *out, vec2f *in);
    static void SetControllerWalk(ControllerFull *controller, vec2f *dir);
    static void SetControllerRun(ControllerFull *controller, vec2f *dir);
    static void ClearInputMoveFlags(playerData *p);
    static void SetAiDest(playerData *p,float x,float y,float rad,u16 flag);
    static void ResetMoveQueue(playerData *p);
    static void SetFacing(playerData *p, float x, float y);
    static void MoveTo(playerData *p);
    static void SetCombatMove(playerData *p,vec3f *pos,float speed);
    static void UnsetFlag4(playerData *p);
};

//TODO: Rename some of the following to use Actor namespace

void MapCellOffset(u8 index, vec2f *out);
void InitPlayerHandler(Camera_struct *cam, s16 maxPlayers, s32 shadowTexture);
void FreePlayerHandler(void);
u8 PlayerShadowAlpha(PlayerHandler *handler, playerData *p, float dist, u8 alpha);
void playerdata_remove_dcm(playerData *p, u16 slot);
DCMSub2 * AllocPlayerAudio(playerData *p, audioKeyEntryB *entry, u16 type, u16 index);
u8 IsFrozen(playerData *p);
void ProcessPlayers(PlayerHandler *handler, s16 delta);
void FadeTintTo(playerData *p, float time, float r, float g, float b);
void FadeTintOut(playerData *p, float time);
void some_player_render_sub(playerData *p, SceneData *scene, vec3f* pos, u8 alpha, s16 delta);
void set_sun_light(SceneData *scene, u16 flag, voxelObject* obj, u8 alpha, s16 delta);
Gfx * renderPlayers(PlayerHandler *handler,Gfx *g,s16 delta,s16 water,s16 trans);
void edit_playerdat_combat_pos(playerData *p, vec3f *target, float unused); // callers pass combatMoveSpeed, never read
void FreeItemModel(attachmentNode *node);
void AttachItemToPlayer(playerData *p, u16 pos, u32 borg5);
void FreeAttachmentFromPlayer(playerData *p, u16 pos);
void ChangeAttachmentNode(playerData* p, u16 pos, u16 node, char* file, u16 line);
void ShowAllActors(void);
void UnloadModel(playerData *p);
void FreeAllActors(void);
void camera_control_update_(float x, float y, vec2f* view, vec2f* out);
void setCombatCameraMode(u16 mode);
void SetPlayerMoveToQueue(playerData *p, float x, float y, float rad, u16 walk);
void NextQueuedDestination(playerData *p);
void FinishOrders(playerData *p);
void debug_sub_3(void);
Gfx * renderPlayerShadows(PlayerHandler *handler,Gfx *gfx);

//audiokey.cpp

audiokey_struct * load_audiokey();
void Audiokey_free(audiokey_struct *p);
void PlayKeyedSounds(playerData *pDat,audioKeyEntryB *UAS,u16 id1,u16 id2,u16 amp,u8 vol,u8 pan
                 ,u8 *arr,u8 arrsize,u16 type);
bool PlayActorAudioKey(playerData *pDat,audiokey_struct *key,audiokeyEntryA *actor,u16 id1,u16 id2,
                 u16 amp,u8 vol,u8 pan);
bool PlayQueuedSpellSound(playerData *pDat,u16 id1,u16 id2,u16 amp,u8 vol,u8 pan);
void player_audiokey(playerData *pDat,u16 id1,u16 id2,u16 amp);
extern audioKeyEntryB audioKeyEntryB_ARRAY_800ee9d0[];
extern u8 audiokey_unk1[][3];
extern u8 audiokey_unk2[][3];
extern u8 audiokey_unk3[][3];
extern u8 audiokey_unk4[][3];
extern u32 u32_ARRAY_800eec98[];
extern u32 u32_ARRAY_800eee18[];
extern u32 u32_ARRAY_800ef010[];

extern u32 _bigw_flag; //used for "!bigw" cheat
extern u32 _balloon_flag; //used for "!balloon" cheat
extern u32 _flea_flag; //used for "!flea" cheat

extern u16 ProcessPlayersTally;

extern u32 some_borg5;

// Alaron's last two safe spots ([0] newest), used to rescue him after a bad fall,
// and the map cell numbers (mapShort1/2) that go with them.
extern vec3f player_coords[2];
extern s16 map_shorts[2][2];
void Port_FirmPlacesForget();   // PORT FIX: a save loaded or a new game: the rescue's level places (Actor.cpp) are the last game's

//shorthand for player actor object
#define gPlayer gGlobals.playerCharStruct.playerDat 