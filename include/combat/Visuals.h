// Spell, attack and potion effects drawn in combat.
// Code: src/combat/visuals/SpellVisuals.cpp, src/combat/visuals/PotionEffect.cpp, src/combat/visuals/AttackVisuals.cpp, src/combat/visuals/TargetVisuals.cpp

#pragma once

#include "gameclasses/PlayerData.h"

// Flags of a slot in any of the three pools.
enum SpellVisFlags{
    SPELLVISUAL_ALLOCED=1,     // the slot is in use
};

// Flags of a cast (SpellVisualTypeA::flags).
#define CASTVIS_LIGHT_ENDED  0x200  // Light/Darkness: the spell has ended

// Flags of an effect (SpellVisualTypeB::flags).
#define EFFECTVIS_START_ANI  0x10   // Borg7: start its animation on the next frame
#define EFFECTVIS_TO_LOAD    0x20   // Borg5 scene: its turn has come, load it
#define EFFECTVIS_SHOWING    0x40   // Borg5 scene: loaded, fading in and out
#define EFFECTVIS_SHOWN      0x80   // Borg5 scene: shown, free it and start the next
#define EFFECTVIS_CAST_ENDED 0x100  // the cast has ended
#define EFFECTVIS_DONE       0x400  // finished: the slot can be freed

// Flags of an actor slot (SpellVisualTypeC::flags).
#define ACTORVIS_TINTED      2      // tinted (and without fog) for a while
#define ACTORVIS_LEFT        8      // left the battle: effects stop following it

// Effect types (SpellVisualTypeB::type): which Borg file is shown.
enum SpellVisEffectType {
    SPELLVIS_CASTER,       // Borg7 on the caster
    SPELLVIS_TARGET,       // Borg7 on the target
    SPELLVIS_POTION,       // Borg7 of a potion
    SPELLVIS_SPECIAL_A,    // fixed Borg7 0x1CAA (cast mode -2)
    SPELLVIS_SPECIAL_B,    // fixed Borg7 0x37F1 (cast mode -1)
    SPELLVIS_SPELL_SCENE,  // Borg5 scene of a spell (fades in and out)
    SPELLVIS_POTION_SCENE  // Borg5 scene of a potion
};

// One cast of a spell (or drink of a potion): ties its effects together.
struct SpellVisualTypeA {
    u32 SpellID;      // spell (or potion) id
    u32 flags;
    s16 casterSlot;   // actor slot of the caster
    s16 targetSlot;   // actor slot of the target
    s16 casterEffect; // effect slots (-1: none)
    s16 targetEffect;
    s16 sceneEffect;  // the Borg5 scene
    u8 unused12;
    u8 unused13;
};
// One visual effect: a Borg7 animation or a Borg5 scene.
struct SpellVisualTypeB {
    union{
      SceneData* SceneDat;
      Borg7Header *b7;
    };
    vec3f pos; //position of effect
    vec3f loc3Pos; //position of Locator#3
    float height; //height of associated entity
    u32 borgIndex;
    u32 memNeeded; //estimated memory required for effect
    u32 flags;
    u16 ownerSlot;    // the actor slot it belongs to
    u8 type;          // SpellVisEffectType
};


// One actor taking part in spell visuals.
struct SpellVisualTypeC {
    playerData *playerDat;
    u32 flags;
    s16 useCount;      // casts using this slot
    s16 timer;         // tint frames left
    s16 petrifyCount;  // petrify effects on it
    u16 scenesWaiting; // Borg5 effects waiting to be shown
    u16 lastScene;     // last Borg5 effect shown
    u8 unused12;
    u8 unused13;
};

#define SpellVisCountA 64
#define SpellVisCountB 128
#define SpellVisCountC 16
// All spell visuals: three pools of slots, each with a stack of free slot numbers.
struct SpellVisuals_struct {
    SpellVisualTypeA *casts;
    SpellVisualTypeB *effects;
    SpellVisualTypeC *actors;
    s16 *freeCasts;
    s16 *freeEffects;
    s16 *freeActors;
    float sceneAlpha;     // scenes fade out (1 to 0) while a spell is being cast
    int sceneLifespan;    // frames a Borg5 scene is shown
    u32 sceneTime;        // frames it has been shown
    s16 castTimer;        // frames left of the casting pause
    s16 skyDimTimer;      // frames left of the sky dimming
    u16 castCount;
    u16 effectCount;
    u16 actorCount;
    u16 scenesWaiting;    // Borg5 effects waiting to be shown, all actors
    u8 skyDimmed;
};

extern s32 gSpellCastFade;  // 0-30: how far the scenes have faded out for a cast
extern u8 gSceneLoadDelay;  // frames until the next Borg5 scene may load
extern u8 gSpellVisualsActive; // Rev 1 only (0x800E3250): set by InitSpellVisuals
extern SpellVisuals_struct SpellVisuals;

//rename with "CombatSpellVisuals" namespasce?

void InitSpellVisuals();
void DimSkyForCast(void);
void UpdateCasts(int delta);
void clear_SpellVisuals_ptr0_entry(s16 index);
s16 GetActorSlot(playerData *actor); // s16: the ROM sign-extends the result
void TintActor(s16 index);
void spellvisuals_petrify(s16 index);
void spellvisuals_petrify_2(s16 index);
void QueueScene(s16 index, s16 fx);
s16 NextScene(s16 index);
void UpdateTints(int delta);
void ReleaseActorSlot(s16 index);
s16 StartEffect(s16 actorSlot,u32 id,u8 type);
void LinkEffectScenes(s16 fx, s16 from, s16 to);
void StopEffectEmitters(s16 index);
void ShowScene(s16 index);
void processSpellVisuals(u32 delta);
Gfx * RenderSpellEffects(Gfx *g,int delta); // delta unused, but SpellVisualsFrame passes it
void FreeEffect(s16 index);
u16 StartSpellVisuals(playerData *caster,playerData *target,u32 spell,s32 mode);
u16 SpellVisuals_InitEffect(playerData *actor, u32 potion);
Gfx * SpellVisualsFrame(Gfx *g,int delta); // int: delta is passed on unmasked
void EndCastVisuals(int index);
void StopFollowingActor(playerData *actor);
void combatspellvisuals_free(void);

u32 ret0_80096300(u32 spell);
s32 getSpellB7_2(u32 spell,u32 *memNeeded);
bool some_spellEnum_bool(u32 spell);
s32 getSpellBorg7(u32 spell,u32 *memNeeded);
s32 getSpellBorg5(u32 spell,u32 *memNeeded);
s32 GetPotionB7(u32 potion,u32 *memNeeded);
s32 getPotionB5(u32 potion,u32 *memNeeded); // (u32 ids: the ROM never masks them)
bool IsFlyingMonster(int entity);
void noop_800969a4(void);

//CombatPotionEffect.cpp

void NOOP_800941E0();
u16 InitPotionEffect(playerData *actor,u32 potion); // (u32: the ROM passes it on unmasked)
Gfx * ret_a0_80094204(Gfx *g, s16 delta);
void EndPotionVisuals(int index);
void PotionVisualsStopFollowing(playerData *actor);
void NOOP_80094244();

struct CombatTargetVisual {
    playerData *playerdat_;
    u16 time;
    u8 byte0x5;
    u8 unk0x7;
};

struct CombatTargetVisualsHandler {
    CombatTargetVisual *pointer;
    u32 entCount;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatTargetVisuals {
    static void Init();
    static void Render(u8 spellTargets,s32 delta); // (u8: the ROM masks it; s32: delta is used unmasked)
    static void Free();
};

struct AttackVisualStruct3 {
    Borg7Header *borg7;
    playerData *player;
    vec3f pos;
    u32 unk14;
    u32 flag;
};
//Attack visual effects. Initalized, freed, Render func called, but nothing calls Add() to use them. Essentialy unused.
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CombatAttackVisuals {
    static void Init();
    static void Add(playerData *target, u32 type);
    static Gfx * Render(Gfx *g,u32 delta);
    static void FreePlayer(playerData *actor);
    static void Free();
    static u32 GetAttackActor(u32 type);
};