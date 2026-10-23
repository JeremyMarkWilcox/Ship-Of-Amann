// Particles and particle emitters.
// Code: src/engine/Particles.cpp

#pragma once

#include "engine/collision/collide.h"

// Forward declarations: these types are used below before their definitions.
struct ParticleHeadStruct;
struct ParticleEmmiter;
struct Particle_s;

typedef void(*ParticleFuncA)(ParticleHeadStruct*,ParticleEmmiter*);
typedef void(*ParticleFuncB)(ParticleHeadStruct*,ParticleEmmiter*);
typedef void(*ParticleFuncC)(ParticleHeadStruct*,ParticleEmmiter*,Particle_s*);

#define ParticleMAX 0x180 //max particles when expansion pack used
#define ParticleJ0 0x40 //max particles with jumper pak and GameMode_Trek
#define ParticleJ1 0x60 //max particles with jumper pak and GameMode_Combat
#define ParticleJ2 0x10 //max particles with jumper pak and GameMode_Title
#define ParticleEmmiMAX 0x10 //max particle emmiters

struct Particle_s {
    s16 id; // s16: the ROM loads it with lh
    s16 lifespan;
    s16 changer; // id of the hidden particle whose colorB changes this one (-1: none); s16: compared with -1 after lh
    s16 next; // next particle of the emitter's chain (index, -1: end)
    s16 prev; // previous particle of the chain; s16: used as an index after lh
    u16 flags;
    vec3f pos;
    vec3f vel;
    vec2f scale;
    vec4f colorA;
    vec4f colorB;
    vec4f precipPos;
    u32 unk0x5c; /* unused? */
    Mtx scaleMtx[2];
    Mtx translateMtx[2];
    Mtx alignMtx;
};

enum ParticleFlag{
    PARTICLE_0001=1,
    PARTICLE_0002=2,
    PARTICLE_0004=4, //use object's align mtx instead of particle heads'
    PARTICLE_0008=8,
    PARTICLE_0010=0x10, //particle visibility?
    PARTICLE_0020=0X20,
    PARTICLE_0040=0X40, //use colorB(w) to scale change over time.
    PARTICLE_0080=0X80, //use colorB(x,y,z) to change position over time.
    PARTICLE_0100=0X100, //use colorB(x,y,z) to change velocity over time.
    PARTICLE_0200=0X200, //use colorB(x,y,z,w) to change colorA over time.
    PARTICLE_0400=0X400, //use colorB(x,y) to change scale over time.
    PARTICLE_0800=0X800, //use colorB(x,y,z,w) to change colorB over time.
    PARTICLE_1000=0X1000, //unused?
    PARTICLE_2000=0X2000, //unused?
    PARTICLE_4000=0X4000, //disable colorB's effects over time
    PARTICLE_8000=0X8000, //active flag?
};

struct ParticleEmmiter {
    u16 ID;
    s16 lifespan;
    s16 lifespanemmiter; // s16: the ROM loads it with lh and clamps it at 0
    s16 spawnTimer; // frames until the next particles are made
    s16 count; // at 0x8, signed (Weather::ProcessWeather converts floats with trunc.w)
    s16 texture;
    u16 flags; //uses PartEmmiFlags. At 0xC (chestBoom.cpp reads it with lhu 0xC)
    u8 unk0x6; //(padding?)
    u8 unk0x7;
    float height;
    Particle_s *particles;
    u8 unk0x18;
    u8 unk0x19;
    s16 partLifespan; // lifespan given to each new particle
    u32 unk1c[2]; // 4-byte aligned in the ROM (a u64 would move the fields after it)
    vec3f pos;
    vec3f vel;
    u8 unk3c[4];//unused?
    float maxHeight; // chest explosion: how high the embers may rise
    vec4f colvec4;
    vec4f randVec;
    u8 unk0x64[340]; /* unused? */
    ParticleFuncA funcA;
    ParticleFuncB funcB;
    ParticleFuncC funcC;
    void * object; //varies
    ParticleEmmiter *link;
    SceneData *sceneDat;
    collisionSphere collision;
};

enum PartEmmiFlags{
    PARTEMMI_0001=1, //free after timeout
    PARTEMMI_0002=2, //finite lifespan?
    PARTEMMI_0004=4,
    PARTEMMI_0008=8, //unused?
    PARTEMMI_0010=0x10, //unused?
    PARTEMMI_0020=0X20, //unused?
    PARTEMMI_0040=0X40, //unused?
    PARTEMMI_0080=0X80, //unused?
    PARTEMMI_0100=0X100, //unused?
    PARTEMMI_0200=0X200, //unused?
    PARTEMMI_0400=0X400, //unused?
    PARTEMMI_0800=0X800, //unused?
    PARTEMMI_1000=0X1000,
    PARTEMMI_2000=0X2000,  //use collision position
    PARTEMMI_4000=0X4000, //particles have max height
    PARTEMMI_8000=0X8000, //active?
};

struct ParticleHeadStruct {
    Particle_s *particles;
    s16 particleindecies[ParticleMAX+2];
    ParticleEmmiter *Emmiter;
    s16 emmitterIndecies[ParticleEmmiMAX];
    Borg1Header **ppTextures;
    s16 TextureCount;
    u8 unk322[2]; //align bytes?S
    float gray;
    Borg9Data *borg9dat;
    u16 particleStructCount;
    s16 count1; // s16: the ROM loads it with lh
    s16 count2;
    u16 unk0x342;
    u32 unk344;
    Mtx alignMtx[2];
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Particle {
    static void InitParticle(Particle_s *part, s16 id);
    static void InitParticles(ParticleHeadStruct *head);
    static void InitEmmiter(ParticleEmmiter *emmi, s16 id);
    static void InitEmmiters(ParticleHeadStruct *head);
    static void LoadTextures(ParticleHeadStruct *head, s16 count, s32 *textures);
    static void FreeTextures(ParticleHeadStruct *head);
    static void InitParticleHead(ParticleHeadStruct *head,Borg9Data *borg9,s16 partCount,s16 textCount,s32 *textureP);
    static void FreeEmmiters(ParticleHeadStruct *head);
    static void UpdateParticle(ParticleHeadStruct* head, vec4f* change, u16 flag, s16 index, float delta);
    static void ApplyVelocity(ParticleHeadStruct *head, ParticleEmmiter *emmi, s16 index, float delta);
    static void ProcessAndRenderParticleHead(Gfx** gg, ParticleHeadStruct* head, vec3f* camera, s16 delta, u16 buffer, u16 zBuffer);
    static bool LinkParticle(ParticleHeadStruct *head, ParticleEmmiter *emmi, Particle_s *part);
    static void UnlinkParticle(ParticleHeadStruct *head, Particle_s *part);
    static Particle_s * TakeFreeParticle(ParticleHeadStruct *head, s16 lifespan);
    static Particle_s * AddParticle(ParticleHeadStruct *head, ParticleEmmiter *emmi, s16 lifespan);
    static Particle_s * AddChangerParticle(ParticleHeadStruct *head, ParticleEmmiter *emmi, s16 lifespan);
    static void FreeParticle(ParticleHeadStruct *head, Particle_s *part);
    static bool MoveParticleToEmitter(ParticleHeadStruct *head, ParticleEmmiter *emmi, Particle_s *part);
    static ParticleEmmiter * AllocParticleEmitter(ParticleHeadStruct *head,s16 lifespan,s16 texture,s16 count,
            ParticleFuncA func__,ParticleFuncB initFunc,ParticleFuncC tickFunc,void *object,ParticleEmmiter *link);
    static void FreeParticleEmitter(ParticleHeadStruct *head, ParticleEmmiter *emmi);
    static void ResetEmmiter(ParticleHeadStruct *head, ParticleEmmiter *emmi);
    static void ResetEmmiters(ParticleHeadStruct *head);
    static float OneOverLifespan(Particle_s *part);
    static void SetColorA(Particle_s *part, float r, float g, float b, float a);
    static void SetPos(Particle_s *part, float x, float y, float z);
    static void SetVel(Particle_s *part, float x, float y, float z);
    static void SetScale(Particle_s *part, float x, float y);
    static void SetColorB(Particle_s *part, float r, float g, float b, float a);
    static void SetFlag(Particle_s* part, u16 flag);
    static void UnsetFlag(Particle_s* part, u16 flag);
    static void SetEmmiterFlags(ParticleEmmiter* emmi, u16 flag);
    static void UnsetEmmiterFlags(ParticleEmmiter* emmi, u16 flag);
    static void SetEmmiterHeight(ParticleEmmiter *emmi, float height);
    static void UnsetEmmiterFlag4000(ParticleEmmiter *emmi);
    static Gfx * GraphicsInit(Gfx *g,ParticleHeadStruct *pHead,vec3f *v,u16 buffChoice);
    static Gfx * SetGeoMode(Gfx *g, u16 zBuffer, u8 unused); // the ROM passes one more (unused) argument
    static void RenderParticles(Gfx **gg, ParticleHeadStruct *head, Particle_s *part, Borg1Header *texture, u16 buffer);
    static SceneData * GetLocatorScene(SceneData *scene, u16 which);
    static ParticleEmmiter * AllocBorg5Particle(ParticleHeadStruct *head, SceneData *scene, Borg5_particle *dat);
    static void UnsetSceneEmmiter(ParticleHeadStruct *head, SceneData *scene);
    static bool SceneHasEmmiter(ParticleHeadStruct *head, SceneData *scene);
};
//shorthand for particle emmiter creatiom
#define NewParticleEmmiter(lifespan,texture,count,func__,initFunc,tickFunc,object,link)\
Particle::AllocParticleEmitter(&gGlobals.gameVars.particleHead,lifespan,texture,count,func__,initFunc,tickFunc,object,link)

//used by PlaneObj as well. sets vertex data
void SetVtx(Vtx_t *v,float x,float y,float z,u16 flag,u16 U,u16 V,u8 R,u8 G,u8 B,u8 A); // U, V: u16 (the ROM loads them with lhu)
void BorgParticleEmitterCallback(ParticleHeadStruct *head, ParticleEmmiter *emmi);
void BorgParticleEmitterB(ParticleHeadStruct *head, ParticleEmmiter *emmi);

void noop_800b40a4(u16 x, u16 y);
//found at the bottom of the .rodata section
void passto_noop_800b40a4();
#define PartRand struct_unk_.particleRngSeed //dunno why the RNG seed is in this multi-purpose struct...