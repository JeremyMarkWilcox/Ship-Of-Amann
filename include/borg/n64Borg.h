// Loading, animating and freeing Borg assets (the N64Borg system).
// Code: src/borg/Anim.cpp, src/borg/BorgMain.cpp, src/borg/CollisionMaterial.cpp, src/borg/GameStates.cpp

#pragma once

#include "borg/Borgindecies.h"
#include "borg/borg5.h"
#include "borg/borg7.h"
#include "borg/borg8.h"
#include "borg/borg9.h"
#include "borg/borg12.h"
#include "borg/borg13.h"
#include "engine/heapN64.h"
#include "engine/graphics.h"


/*"Borg" files are the art/level/cutscene assets of the game, in 15 different categories:
0-Unused, therefore, unknown. init/free code still ingame. earliest known name is an abreviation of "GEN"
1-Textures. Raw data has bitmap "interleaved" every even row.
2-Geometry data. contains verts and ucode (primariliy G_TRI1)
3-Scene perspective data (fov,clipping planes, ect.)
4-light object data
5-Model data. uses the aformentioned types.
6-animation data.
7-Actor models.
8-Images. used for UI, primarily. Easily viewable in Texture64 when extracted.
9-Map data. contains collision and object data
10-unused. refered internally in Debug as "CollisionMaterial"
11-DCM instrument for SFX and BGM. 44.1KHz mono PCM of 8 or 16BE bits
12-Sound/music sequence using Borg11 samples
13-Dialogue/cutscenes.
14-unused. refered internally in Debug as "GameState"*/


void borg1_func_a(Borg1Data *texture);
u8 InitBorgTexture(Borg1Header *header, Borg1Data *texture);
void borg1_free(Borg1Header *header);
void borg2_func_a(Borg2Data *geo);
u8 borg2_func_b(Borg2Header *header, Borg2Data *geo);
void borg_2_free(Borg2Header *header);
void borg4_func_a(void* light);
u8 borg4_func_b(void* x,void* y);
void Borg4_free(borgHeader *header);
void borg3_func_a(Borg3Header *header);
u8 borg3_func_b(void* header, void* data);
void borg5_func_a(Borg5Header* header);
u8 InitBorgScene(Borg5Header *header, void* data);
void borg5_free(Borg5Header *header);
void borg6_func_a(Borg6Data* anim);
u8 borg6_func_b(Borg6Header *header, Borg6Data *anim);
void borg_6_free(Borg6Header *header);
void borg7_func_a(Borg7Header *header);
u8 borg7_func_b(Borg7Header *header, Borg7Data *data);
void borg7_free(Borg7Header *header);
void set_AnimCache(u8 on);


//n64borg/CollisionMaterial.cpp

u8 borg10_func_b(void *x,void *y);
void borg10_func_a(void *x);
void borg_10_free(s32 *arg0);
void * get_borg_10(s32 arg0);
void passto_borg_10_free(s32 *arg0);


//n64borg/GameStates.cpp

u8 borg14_func_b(void *x,s32 y);
void borg14_func_a(void *arg0);
void ofunc_borg14_free(s32 *arg0);
void * get_borg_14(s32 arg0);
void passto_borg_14_free(s32 *arg0);

//n64borg/anim.cpp

void ForgetLastTexture();
void SetAnimUnusedPointer(void* p);
s8 GetN64ImageDimension(s16 type); // the ROM sign-extends the type (lh)
int GetBitmapSize(int h,int w,s32 d);
u32 half(int x);
int getPow2(u32 x);
s32 Log2Ratio(s32 x, s32 y);
Gfx * PrepareTexture(Gfx *g, Borg1Header *b1, u8 bufferchoice);
void moveBitmap32(Borg1Header *b1, int amount);
void moveBitmap16(Borg1Header *b1, int amount);
void SwapMovingTexture(Borg1Header *b1);
Gfx * borganim_LoadTextureImage(Gfx *gfx, Borg1Header *b1);
Gfx * loadTextureImage(Gfx *gfx, Borg1Header *b1, Borg2Struct *material);
Gfx * DrawSceneExtraLists(Gfx *g, SceneData *scene, int frame);
void Borg5Transform_op0(Borg5Transform *t, MtxF_t *mf);
void Borg5Transform_op1(Borg5Transform *t, MtxF_t *mf);
void Borg5Transform_op2(Borg5Transform *t, MtxF_t *mf);
void Borg5Transform_op3(Borg5Transform *t, MtxF_t *mf);
void Borg5Transform_op4(Borg5Transform *t, MtxF_t *mf);
void Borg5Transform_ops(Borg5Transform *t, MtxF_t *mf);
void ApplyScaleColumn(MtxF_t *in,MtxF_t *out);
void CopyMatrixUnscaled(MtxF_t *in,MtxF_t *out);
void ComputePartMatrices(Borg5Transform *t, MtxF_t *parent);
void ComputeSceneMatrices(SceneData *scene);
void ComputeSceneMatricesFrom(SceneData *scene, MtxF_t *mf);
void ComputeModelMatrices(SceneData *scene, MtxF_t *mf);
void ConvertSceneMatrices(SceneData *scene);
void MoveSceneParts(SceneData *scene, vec3f *offset);
void StorePartMovement(SceneData *scene);
void RememberPartPositions(SceneData *scene);
void ConnectBorg6ToScene(SceneData *scene, Borg6Header *b6);
void Scene_SetBorg6(SceneData *scene,Borg6Header *b6);
void unlinkBorg6(Borg6Header *b6);
void SetModelCameraViewport(Borg5Header *b5, s32 x0, int y0, s32 x1, int y1);
void SetSceneViewport(SceneData *scene, Vp *vp);
SceneData * BorgAnimLoadScene(u32 borg_5);
void borganim_free(SceneData *scene);
Borg6Header * loadBorg6(int index);
void passto_borg_6_free(Borg6Header *b6);
Borg7Header * loadBorg7(u32 index,struct ParticleHeadStruct *pHead);
void Borg7_Free(Borg7Header *b7);
void Borg7_StartAnimation(Borg7Header *b7);
void Borg7_StopAnimation(Borg7Header *b7);
void Borg7_RestartAnimation(Borg7Header *b7);
void takeBranch(Borg7Header *b7, Borg7Struct2 *branch);
void animate_borg7(Borg7Header *b7);
bool Borg7_AnimationExpired(Borg7Header *b7);
void Borg7_DoNothing();
void Borg7_SetAnimation(Borg7Header *b7, s16 ani); // s16: callers load the value with lh
bool Borg7_TickOnce(Borg7Header *b7);
bool Borg7_TickAnimation(Borg7Header *b7, int delta);
u16 Borg7_GetAniTime(Borg7Header *b7);
void Borg7_StartParticles(Borg7Header *b7);
Gfx * Borg7_Render(Gfx *g, Borg7Header *b7);
void StartChannel(struct Borg6Struct5 *channel);
void ApplyTrack(Borg6Struct4 *track, float weight);
void ApplyFloatTrack(Borg6Struct4 *track, float weight);
void ApplyPartTrack(Borg6Struct4 *track, float weight);
void ResetTrackValues(Borg6Struct4 *track);
void StartTrackChannels(Borg6Struct4 *track);
void RestartSceneAnimations(SceneData *scene);
void AdvanceTrack(Borg6Struct4 *track);
void AdvanceFirstTrack(Borg6Header *b6, int ticks);
Gfx * BorgAnimDrawScene(Gfx *g,SceneData *scene);
void TickSceneAnimation(SceneData *scene);
void EmptyLoops(void);
Gfx * ResetRenderState(Gfx *G);
Gfx * setStaticMode(Gfx *g);
Gfx * SetRenderModeAndColor(Gfx *gfx);
void SetLightCameraPos(vec3f *v);
Gfx * gsAnimationDataMtx(Gfx *G, SceneData *scene);
Gfx * BorgAnimDrawSceneRaw(Gfx *g, SceneData *scene);
void NOOP_800a2448(); // takes no argument: app.cpp calls it without one (ROM)
Gfx * ret_A0(Gfx *g);


typedef void (*BorgFuncA)(void*);
typedef u8 (*BorgFuncB)(void*,void*);

extern u32 borgFlag;
extern BorgFuncA borg_funcs_a[];
extern BorgFuncB borg_funcs_b[];
//for header sizes that use pointer to data
#define BorgHSize(x) (sizeof(Borg##x##Header)-sizeof(Borg##x##Data*))
//for header sizes that use copy of data
#define BorgHSize2(x) (sizeof(Borg##x##Header)-sizeof(Borg##x##Data))
//sizeof(BorgXHeader)-sizeof(BorgXData* or BorgXData)
extern s32 gBorgHeaderSizes[15];
extern u8 AnimCache;
extern unsigned int borg_mem[15]; // int-sized, not u32 (long): takeBranch reads it past a u32 store
extern u32 borg_count[15];
extern borgHeader** gBorgpointers;
// Users of each loaded file. PORT FIX: 16 bits (the ROM's are signed bytes: lb and blez). A texture every cell's rocks share has
// more than 127 users with DRAW DISTANCE's cells loaded: the count went round, and the file was freed while in use: a crash.
extern s16* gBorgBytes;
extern void* BorgListingPointer;
extern void* borgFilesPointer;
extern u32 borgTotal;


//macro used to adjust offsets in header
// PORT: decltype (was GCC's __typeof__, which MSVC lacks)
#define SetPointer(x,f) x->f= (std::remove_reference_t<decltype(x->f)>)((uintptr_t)&x+(uintptr_t)x->f)
//same as SetPointer(), but makes sure there is an offset
#define CheckSetPointer(x,f) if(x->f) SetPointer(x,f)


