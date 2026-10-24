// SceneData, a model instance ready to draw (Borg 5 plus animations, lights and tint), and the Scene functions that use it.
// Code: src/borg/Scene.cpp

#pragma once

#include "borg/n64Borg.h"

#define MAX_LOCATORS 7
struct SceneData {
    Borg5Header *borg5;
    Borg6Header *borg6;
    u8 unk8[0x50];
    void* segmentData; //extra display lists + their segment 0xA data (only DrawSceneExtraLists, unused, reads it)
    u8 unk5c[0x2c];
    MtxF_t matrixA;
    MtxF_t matrixB;
    MtxF_t matrixC;
    MtxF_t matrixD;
    MtxF_t matrixE;
    vec3f scalar;
    int locators[MAX_LOCATORS+1];
    u32 flags;
    u16 aniTime;
    u8 aniSpeed;
    u8 perspNormIndex;
    vec4f colorFloats;
    int fogMin;
    int fogMax;
    Color32 fogColor;
    Light DirLights[7]; //"pad" fields are also set (to 0) for some reason.
    Light envLight;
    u32 maxLights; /* no more than 7 */
    u32 currLights;
    ParticleHeadStruct *particleHead;
    SceneData* locatorScene1;
    SceneData* locatorScene2;
    u8 sceneTicked;
    char borg5_char[11]; //only 5 chars used, rest may be align/unused bytes
};

enum SceneFlags{
    SCENE_0001=1, //unused?
    SCENE_0002=2, //unused?
    SCENE_0004=4, //copies matrix to some_mtx, some_mtx is Identity otherwise
    SCENE_0008=8, //skips a matrix calculation
    SCENE_0010=0x10, //changes a matrix calculation
    SCENE_0020=0x20, //skips a matrix calculation
    SCENE_0040=0x40, //skip perspective normalizing dlist
    SCENE_0080=0x80, //related to lighting
    SCENE_0100=0x100, //use fog
    SCENE_0200=0x200, //can be set,unread?
    SCENE_0400=0x400, //unused?
    SCENE_0800=0x800, //unused?
    SCENE_1000=0x1000, //unused?
    SCENE_2000=0x2000, //unused?
    SCENE_4000=0x4000, //skip perspective matrix copy(?)
    SCENE_8000=0x8000, //related to lighting
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Scene {
static void MatrixASetPos(SceneData* scene, float x, float y, float z);
static void MatrixATranslate(SceneData* scene, float x, float y, float z);
static void MoveMatrixA(SceneData* scene, float x, float y, float z);
static void MatrixARotate(SceneData* scene, float pitch, float roll, float yaw);
static void TurnMatrixA(SceneData* scene, float pitch, float roll, float yaw);
static void SetMatrixAAxisRotation(SceneData* scene, vec3f *axis, float angle);
static void TurnMatrixAAxis(SceneData* scene, vec3f *axis, float angle);
static void MatrixANormalizeScale(SceneData* scene, float x, float y, float z);
static void ScaleBodyPart(SceneData* scene, float x, float y, float z);
static void MatrixAAlign(SceneData* scene, float x, float y, float z, float angle);
static void MatrixBPos(SceneData* scene, float x, float y, float z);
static void MatrixBTranslate(SceneData* scene, float x, float y, float z);
static void MoveMatrixB(SceneData* scene, float x, float y, float z);
static void MatrixBRotate(SceneData* scene, float pitch, float roll, float yaw);
static void TurnMatrixB(SceneData* scene, float pitch, float roll, float yaw);
static void MatrixBCopyTo(SceneData* scene, MtxF_t *mf);
static void SetFlag40_800a7af8(SceneData* scene);
static void UnsetFlag40_800a7b08(SceneData* scene);
static void SetFlag80_800a7b1c(SceneData* scene);
static void UnsetFlag80_800a7b2c(SceneData* scene);
static Borg5Transform * GetCameraPart(SceneData* scene);
static void LookAt(SceneData* scene, float posx, float posy, float posz, float aimx, float aimy, float aimz, float upx, float upy, float upz);
static void SetFOV(SceneData* scene, float fov);
static float GetFOV(SceneData* scene);
static void SetNearFarPlanes(SceneData* scene, float nearPlane, float farPlane);
static float GetFarplane(SceneData* scene);
static float GetNearplane(SceneData* scene);
static void SetCameraUnk0(SceneData* scene, float value);
static float GetCameraUnk0(SceneData* scene);
static void SetAspectRatio(SceneData* scene, float aspect);
static float GetAspectRatio(SceneData* scene);
static void SetCameraViewport(SceneData* scene, float x0, float y0, float x1, float y1);
static void SetCameraUnk10(SceneData* scene, float value);
static void SetFlag4(SceneData* scene);
static void UnsetFlag4(SceneData* scene);
static void SetFlag8(SceneData* scene);
static void UnsetFlag8(SceneData* scene);
static void SetFlag10(SceneData* scene);
static void UnsetFlag10(SceneData* scene);
static void SetFlag20(SceneData* scene);
static void UnsetFlag20(SceneData* scene);
static void SetFlag40(SceneData* scene);
static void UnsetFlag40(SceneData* scene);
static void SetFlag80(SceneData* scene);
static void UnsetFlag80(SceneData* scene);
static void SetFlag200(SceneData* scene);
static void UnsetFlag200(SceneData* scene);
static void RestartAnimation(SceneData* scene);
static void SetSpeed(SceneData* scene, s32 speed); // s32: callers pass the value unmasked (Cinematic::Render, RenderFlycam)
static Borg5Transform * GetTransform(SceneData* scene, s32 i);
static void GetTansformPos(SceneData* scene, vec3f *out, s32 i);
static void SetTansformPos(SceneData* scene, vec3f *pos, s32 i);
static void SetFogFlag(SceneData* scene);
static void UnsetFogFlag(SceneData* scene);
static void SetFogColor(SceneData *scene, s32 r, s32 g, s32 b, s32 a);
static void SetFogPlane(SceneData *scene, s32 fogStart, s32 fogEnd);
static void SetPartTint(SceneData *scene, int material, int part, vec4f *tint);
static void SetFlag4000(SceneData *scene);
static void UnsetFlag4000(SceneData *scene);
static void SetModelTint(SceneData *scene, u8 r, u8 g, u8 b, u8 a);
static void SetLightData(SceneData *scene);
static void SceneSetMaxDynamicDirLights(SceneData *scene, u8 max);
static int LengthSquared(u8 a, u8 b, u8 c);
static u16 addLight(SceneData *scene,u8 unused,float X,float Y,float Z,u8 red,u8 green,u8 blue,u8 unused2,u16 start); // ROM: one more (unused) argument before start; returns the slot or 0xFFFF
static void SetLightColors(SceneData *scene, u8 r, u8 g, u8 b, u8 unused); // callers pass a 5th byte (gSkyColor.A)
static bool HasLocator(SceneData *scene, s32 i);
static bool SceneGetLocatorMtx(SceneData *scene, MtxF_t *mf, s32 i);
static bool SceneGetLocatorPos(SceneData *scene, vec3f *pos, s32 i);
static bool SceneGetLocatorNorm(SceneData *scene, vec3f *out, s32 i);
static bool SceneGetLocatorAlign(SceneData *scene, vec3f *out, u32 i);
static void CopyMatrixA(SceneData *scene, MtxF_t* mf);
static void SetParticleHead(SceneData *scene, ParticleHeadStruct *particles);
static void SetLocatorScene1(SceneData *scene, SceneData *other);
static void SetLocatorScene2(SceneData *scene, SceneData *other);
static bool GetRotate(SceneData *scene, vec3f *posOut, vec3f *aimOut, vec3f *upOut);
static void Tick(SceneData* scene);
};
void SceneSetCameraLookAt(SceneData* scene, float posx, float posy, float posz, float aimx, float aimy, float aimz);

void SetMaterialAlpha(SceneData*,s32 ,float);

extern vec3f gAnimationLookatVec;