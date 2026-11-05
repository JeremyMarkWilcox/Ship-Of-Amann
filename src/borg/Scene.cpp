// =============================================================================
// Borg asset system: scene helpers ("scene", class Scene)
//
// Small functions that read or change a scene (a model being drawn, see
// Anim.cpp): its two matrices (A: the model's place in the world, B: the
// camera for models that have one), camera settings (field of view, near/far
// planes, aspect ratio), flags, fog, tint, lights, and the "locators" (named
// points on a model, e.g. a hand that holds a weapon).
// (The original file name was ./src/scene.cpp / scenes.cpp.)
//
// Used by: actors, the world, combat, menus with models, cinematics.
//
// ROM: 0x9E550-0x9FF50 (Rev 1)
//
// All 78 functions match.
// =============================================================================
// BUILD: n64Borg/scene 9e550

#include "port/port_log.h"   // PORT (U25)
#include "globals.h"
#include "include_rom.h"

// Place matrix A (the model in the world) at (x, y, z).
void Scene::MatrixASetPos(SceneData* scene, float x, float y, float z) {
    scene->matrixA[3][0] = x;
    scene->matrixA[3][1] = y;
    scene->matrixA[3][2] = z;
}

// Move matrix A by (x, y, z) in world space.
void Scene::MatrixATranslate(SceneData* scene, float x, float y, float z) {
    scene->matrixA[3][0] += x;
    scene->matrixA[3][1] += y;
    scene->matrixA[3][2] += z;
}

// Move matrix A by (x, y, z) in its own space (unused).
void Scene::MoveMatrixA(SceneData* scene, float x, float y, float z) {
    scene->matrixA[3][0] += scene->matrixA[0][0] * x + scene->matrixA[1][0] * y + scene->matrixA[2][0] * z;
    scene->matrixA[3][1] += scene->matrixA[0][1] * x + scene->matrixA[1][1] * y + scene->matrixA[2][1] * z;
    scene->matrixA[3][2] += scene->matrixA[0][2] * x + scene->matrixA[1][2] * y + scene->matrixA[2][2] * z;
}

// Set matrix A's rotation (in degrees).
void Scene::MatrixARotate(SceneData* scene, float pitch, float roll, float yaw) {
    MtxF_t rot;
    guRotateRPYF(rot, roll, pitch, yaw);
    scene->matrixA[0][0] = rot[0][0];
    scene->matrixA[1][0] = rot[1][0];
    scene->matrixA[2][0] = rot[2][0];
    scene->matrixA[0][1] = rot[0][1];
    scene->matrixA[1][1] = rot[1][1];
    scene->matrixA[2][1] = rot[2][1];
    scene->matrixA[0][2] = rot[0][2];
    scene->matrixA[1][2] = rot[1][2];
    scene->matrixA[2][2] = rot[2][2];
}

// Turn matrix A further by a rotation (unused).
void Scene::TurnMatrixA(SceneData* scene, float pitch, float roll, float yaw) {
    MtxF_t rot;
    guRotateRPYF(rot, roll, pitch, yaw);
    MtxF_t old;
    MTXCPY(old, scene->matrixA);
    some_other_matrix_math(&scene->matrixA, &rot, &old);
}

// Set matrix A to a rotation around an axis (unused).
void Scene::SetMatrixAAxisRotation(SceneData* scene, vec3f* axis, float angle) {
    ofunc_sub_800acc40(&scene->matrixA, axis, angle);
}

// Turn matrix A further around an axis (unused).
void Scene::TurnMatrixAAxis(SceneData* scene, vec3f* axis, float angle) {
    MtxF_t rot, old;
    ofunc_sub_800acc40(&rot, axis, angle);
    MTXCPY(old, scene->matrixA);
    MtxMulRotation(&scene->matrixA, &rot, &old);
}

// Set the model's scale, removing any scale already in matrix A.
void Scene::MatrixANormalizeScale(SceneData* scene, float x, float y, float z) {
    scene->scalar.x = x;
    scene->scalar.y = y;
    scene->scalar.z = z;
    guNormalize(&scene->matrixA[0][0], &scene->matrixA[0][1], &scene->matrixA[0][2]);
    guNormalize(&scene->matrixA[1][0], &scene->matrixA[1][1], &scene->matrixA[1][2]);
    guNormalize(&scene->matrixA[2][0], &scene->matrixA[2][1], &scene->matrixA[2][2]);
    matrix_scale(&scene->matrixA, x, y, z);
}

// Scale the model by (x, y, z) (on top of matrix A's scale).
void Scene::ScaleBodyPart(SceneData* scene, float x, float y, float z) {
    scene->scalar.x = x;
    scene->scalar.y = y;
    scene->scalar.z = z;
    matrix_scale(&scene->matrixA, x, y, z);
}

// Turn matrix A to face along (x, y, z), rolled by `angle`.
void Scene::MatrixAAlign(SceneData* scene, float x, float y, float z, float angle) {
    MtxF_t align;
    guAlignF(align, angle, x, y, z);
    MtxF_t* m = &scene->matrixA;
    (*m)[0][0] = align[0][0];
    (*m)[1][0] = align[1][0];
    (*m)[2][0] = align[2][0];
    (*m)[0][1] = align[0][1];
    (*m)[1][1] = align[1][1];
    (*m)[2][1] = align[2][1];
    (*m)[0][2] = align[0][2];
    (*m)[1][2] = align[1][2];
    (*m)[2][2] = align[2][2];
}

// Place matrix B (the camera) at (x, y, z).
void Scene::MatrixBPos(SceneData* scene, float x, float y, float z) {
    scene->matrixB[3][0] = x;
    scene->matrixB[3][1] = y;
    scene->matrixB[3][2] = z;
}

// Move matrix B by (x, y, z) in world space.
void Scene::MatrixBTranslate(SceneData* scene, float x, float y, float z) {
    scene->matrixB[3][0] += x;
    scene->matrixB[3][1] += y;
    scene->matrixB[3][2] += z;
}

// Move matrix B by (x, y, z) in its own space (unused).
void Scene::MoveMatrixB(SceneData* scene, float x, float y, float z) {
    scene->matrixB[3][0] += scene->matrixB[0][0] * x + scene->matrixB[1][0] * y + scene->matrixB[2][0] * z;
    scene->matrixB[3][1] += scene->matrixB[0][1] * x + scene->matrixB[1][1] * y + scene->matrixB[2][1] * z;
    scene->matrixB[3][2] += scene->matrixB[0][2] * x + scene->matrixB[1][2] * y + scene->matrixB[2][2] * z;
}

// Set matrix B's rotation (in degrees).
void Scene::MatrixBRotate(SceneData* scene, float pitch, float roll, float yaw) {
    MtxF_t rot;
    guRotateRPYF(rot, roll, pitch, yaw);
    scene->matrixB[0][0] = rot[0][0];
    scene->matrixB[1][0] = rot[1][0];
    scene->matrixB[2][0] = rot[2][0];
    scene->matrixB[0][1] = rot[0][1];
    scene->matrixB[1][1] = rot[1][1];
    scene->matrixB[2][1] = rot[2][1];
    scene->matrixB[0][2] = rot[0][2];
    scene->matrixB[1][2] = rot[1][2];
    scene->matrixB[2][2] = rot[2][2];
}

// Turn matrix B further by a rotation (unused).
void Scene::TurnMatrixB(SceneData* scene, float pitch, float roll, float yaw) {
    MtxF_t rot;
    guRotateRPYF(rot, roll, pitch, yaw);
    MtxF_t old;
    MTXCPY(old, scene->matrixB);
    some_other_matrix_math(&scene->matrixB, &rot, &old);
}

// Set matrix B to a copy of `mf`.
void Scene::MatrixBCopyTo(SceneData* scene, MtxF_t* mf) {
    MTXCPY(scene->matrixB, mf);
}

// Set flag 0x40 (unused; the same as SetFlag40).
void Scene::SetFlag40_800a7af8(SceneData* scene) {
    scene->flags |= SCENE_0040;
}
// Clear flag 0x40 (unused; the same as UnsetFlag40).
void Scene::UnsetFlag40_800a7b08(SceneData* scene) {
    scene->flags &= ~SCENE_0040;
}
// Set flag 0x80 (unused; the same as SetFlag80).
void Scene::SetFlag80_800a7b1c(SceneData* scene) {
    scene->flags |= SCENE_0080;
}
// Clear flag 0x80 (unused; the same as UnsetFlag80).
void Scene::UnsetFlag80_800a7b2c(SceneData* scene) {
    scene->flags &= ~SCENE_0080;
}

// The model's camera part, or NULL if it has no camera (unused).
Borg5Transform* Scene::GetCameraPart(SceneData* scene) {
    if (!scene->borg5->dat.borg3P) return NULL;
    return scene->borg5->dat.transforms;
}

// Make matrix B a "look at" matrix: at pos, looking at aim, with `up` as up.
void Scene::LookAt(SceneData* scene, float posx, float posy, float posz, float aimx, float aimy,
                   float aimz, float upx, float upy, float upz) {
    vec3f dir;
    STACK_PAD(dir);
    vec3f side;
    STACK_PAD(side);
    vec3f up;
    STACK_PAD(up);
    dir.x = posx - aimx;
    dir.y = posy - aimy;
    dir.z = posz - aimz;
    guNormalize(&dir.x, &dir.y, &dir.z);
    side.x = upy * dir.z - upz * dir.y;
    side.y = upz * dir.x - upx * dir.z;
    side.z = upx * dir.y - upy * dir.x;
    float length = _sqrtf(SQ(side.x) + SQ(side.y) + SQ(side.z));
    // (the ROM's constant is one bit above 1e-6: the original compiler rounded 0.000001 up)
    if (length < 1.0000000000000002e-6) {
        side = gAnimationLookatVec;  // too short: keep the last good side vector
    } else {
        length = (float)(1.0 / (double)length);
        side.x *= length;
        side.y *= length;
        side.z *= length;
        gAnimationLookatVec = side;
    }
    Vec3Cross(&up, &dir, &side);
    scene->matrixB[3][0] = posx;
    scene->matrixB[3][1] = posy;
    scene->matrixB[3][2] = posz;
    scene->matrixB[0][3] = 0.0;
    scene->matrixB[1][3] = 0.0;
    scene->matrixB[2][3] = 0.0;
    scene->matrixB[0][0] = side.x;
    scene->matrixB[0][1] = side.y;
    scene->matrixB[0][2] = side.z;
    scene->matrixB[1][0] = up.x;
    scene->matrixB[1][1] = up.y;
    scene->matrixB[1][2] = up.z;
    scene->matrixB[2][0] = dir.x;
    scene->matrixB[2][1] = dir.y;
    scene->matrixB[2][2] = dir.z;
    scene->matrixB[3][3] = 1.0;
}

// Point the scene's camera from pos at aim (Y is up).
void SceneSetCameraLookAt(SceneData* scene, float posx, float posy, float posz, float aimx, float aimy, float aimz) {
    Scene::LookAt(scene, posx, posy, posz, aimx, aimy, aimz, 0.0, 1.0, 0.0);
}

// Set the camera's field of view (degrees).
void Scene::SetFOV(SceneData* scene, float fov) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) b3->dat.fovy = fov;
}

// The camera's field of view (75 if the model has no camera).
float Scene::GetFOV(SceneData* scene) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    float fov = 75.0f;
    if (b3) fov = b3->dat.fovy;
    return fov;
}

// Set the camera's near and far planes.
void Scene::SetNearFarPlanes(SceneData* scene, float nearPlane, float farPlane) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) {
        b3->dat.nearplane = nearPlane;
        b3->dat.farplane = farPlane;
    }
}

// The camera's far plane (16000 if the model has no camera).
float Scene::GetFarplane(SceneData* scene) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    float farPlane = 16000.0f;
    if (b3) farPlane = b3->dat.farplane;
    return farPlane;
}

// The camera's near plane (16 if the model has no camera).
float Scene::GetNearplane(SceneData* scene) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    float nearPlane = 16.0f;
    if (b3) nearPlane = b3->dat.nearplane;
    return nearPlane;
}

// Set the camera's first (unknown) value (unused).
void Scene::SetCameraUnk0(SceneData* scene, float value) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) b3->dat.unk0 = value;
}

// Read the camera's first (unknown) value (unused).
float Scene::GetCameraUnk0(SceneData* scene) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    float value = 0.0f;
    if (b3) value = b3->dat.unk0;
    return value;
}

// Set the camera's aspect ratio.
void Scene::SetAspectRatio(SceneData* scene, float aspect) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) b3->dat.aspect = aspect;
}

// The camera's aspect ratio (1.3 if the model has no camera).
float Scene::GetAspectRatio(SceneData* scene) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    float aspect = 1.3f;
    if (b3) aspect = b3->dat.aspect;
    return aspect;
}

// Set the camera's viewport to the rectangle (x0,y0)-(x1,y1) (unused).
void Scene::SetCameraViewport(SceneData* scene, float x0, float y0, float x1, float y1) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) {
        Vp_t* viewport = &b3->dat.viewportP->vp;
        viewport->vtrans[0] = (x0 + x1) * 2.0;
        viewport->vtrans[1] = (y0 + y1) * 2.0;
        viewport->vscale[0] = (x1 - x0) * 2.0;
        viewport->vscale[1] = (y1 - y0) * 2.0;
    }
}

// Set the camera's unknown value at 0x10 (unused).
void Scene::SetCameraUnk10(SceneData* scene, float value) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) b3->dat.unk10 = value;
}

// Set flag 4: matrix A is used (else the identity).
void Scene::SetFlag4(SceneData* scene) {
    scene->flags |= SCENE_0004;
}
// Clear flag 4.
void Scene::UnsetFlag4(SceneData* scene) {
    scene->flags &= ~SCENE_0004;
}
// Set flag 8 (camera: use matrix B as it is).
void Scene::SetFlag8(SceneData* scene) {
    scene->flags |= SCENE_0008;
}
// Clear flag 8.
void Scene::UnsetFlag8(SceneData* scene) {
    scene->flags &= ~SCENE_0008;
}
// Set flag 0x10 (camera: matrix B from the camera part).
void Scene::SetFlag10(SceneData* scene) {
    scene->flags |= SCENE_0010;
}
// Clear flag 0x10.
void Scene::UnsetFlag10(SceneData* scene) {
    scene->flags &= ~SCENE_0010;
}
// Set flag 0x20 (bones are not combined with the root matrix).
void Scene::SetFlag20(SceneData* scene) {
    scene->flags |= SCENE_0020;
}
// Clear flag 0x20.
void Scene::UnsetFlag20(SceneData* scene) {
    scene->flags &= ~SCENE_0020;
}
// Set flag 0x40 (the camera is left alone).
void Scene::SetFlag40(SceneData* scene) {
    scene->flags |= SCENE_0040;
}
// Clear flag 0x40.
void Scene::UnsetFlag40(SceneData* scene) {
    scene->flags &= ~SCENE_0040;
}
// Set flag 0x80 (the model's own lights are not used).
void Scene::SetFlag80(SceneData* scene) {
    scene->flags |= SCENE_0080;
}
// Clear flag 0x80.
void Scene::UnsetFlag80(SceneData* scene) {
    scene->flags &= ~SCENE_0080;
}
// Set flag 0x200.
void Scene::SetFlag200(SceneData* scene) {
    scene->flags |= SCENE_0200;
}
// Clear flag 0x200.
void Scene::UnsetFlag200(SceneData* scene) {
    scene->flags &= ~SCENE_0200;
}

// Choose which of the two matrix buffers is used next (unused).
void SetMatrixBuffer(SceneData* scene, u8 buffer) {
    scene->perspNormIndex = buffer & 1;
}

// Stop the scene's animation and restart it from the beginning (unused).
void Scene::RestartAnimation(SceneData* scene) {
    scene->aniTime = 1;
    scene->aniSpeed = 0;
    RestartSceneAnimations(scene);
}

// Set the animation speed (ticks per frame; 0 stops it).
void Scene::SetSpeed(SceneData* scene, s32 speed) {
    scene->aniSpeed = speed;
}

// Part number `i` of the model.
Borg5Transform* Scene::GetTransform(SceneData* scene, s32 i) {
    return scene->borg5->dat.transforms + i;
}

// The position of part `i` of the model.
void Scene::GetTansformPos(SceneData* scene, vec3f* out, s32 i) {
    Borg5Transform* t = &scene->borg5->dat.transforms[i];
    out->x = t->pos.x;
    out->y = t->pos.y;
    out->z = t->pos.z;
}

// Move part `i` of the model to `pos`.
void Scene::SetTansformPos(SceneData* scene, vec3f* pos, s32 i) {
    Borg5Transform* t = &scene->borg5->dat.transforms[i];
    t->pos.x = pos->x;
    t->pos.y = pos->y;
    t->pos.z = pos->z;
}

// Set the transparency of material `i` (unused).
void SetMaterialAlpha(SceneData* scene, int i, float alpha) {
    if (i >= 0) {
        Borg5Header* b5 = scene->borg5;
        if (i < b5->dat.borg2Count) {
            b5->dat.borg2p[i]->dat->alpha = alpha;
        }
    }
}

// Turn fog on for the scene.
void Scene::SetFogFlag(SceneData* scene) {
    scene->flags |= SCENE_0100;
}
// Turn fog off for the scene.
void Scene::UnsetFogFlag(SceneData* scene) {
    scene->flags &= ~SCENE_0100;
}

// Set the fog colour (each part clamped to 0..255).
void Scene::SetFogColor(SceneData* scene, s32 r, s32 g, s32 b, s32 a) {
    CLAMP(r, 0, 255);
    CLAMP(g, 0, 255);
    CLAMP(b, 0, 255);
    CLAMP(a, 0, 255);
    scene->fogColor.R = r;
    scene->fogColor.G = g;
    scene->fogColor.B = b;
    scene->fogColor.A = a;
}

// Set where fog starts and where it is full (0..1000; they must differ).
void Scene::SetFogPlane(SceneData* scene, s32 fogStart, s32 fogEnd) {
    CLAMP(fogStart, 0, 1000);
    CLAMP(fogEnd, 0, 1000);
    if (fogStart == fogEnd) {
        // move the start down by one, or the end up if the start is already 0
        fogStart = fogEnd - 1;
        if (fogStart < 0) {
            fogStart = fogEnd;
            fogEnd++;
        }
    }
    scene->fogMin = fogStart;
    scene->fogMax = fogEnd;
}

// Set the tint of part `part` of material `material` (unused).
void Scene::SetPartTint(SceneData* scene, int material, int part, vec4f* tint) {
    Borg2Struct* p = &scene->borg5->dat.borg2p[material]->dat->materials[part];
    p->tint.r = tint->r;
    p->tint.g = tint->g;
    p->tint.b = tint->b;
    if (tint->a == 0.0) p->tint.a = 1.0;
    else p->tint.a = (float)(1.0 - tint->a);
}

// Set flag 0x4000 (perspective without the camera matrix).
void Scene::SetFlag4000(SceneData* scene) {
    scene->flags |= SCENE_4000;
}
// Clear flag 0x4000.
void Scene::UnsetFlag4000(SceneData* scene) {
    scene->flags &= ~SCENE_4000;
}

// Tint the whole model (0..255 per colour).
void Scene::SetModelTint(SceneData* scene, u8 r, u8 g, u8 b, u8 a) {
    scene->colorFloats.r = (float)r / 255.0f;
    scene->colorFloats.g = (float)g / 255.0f;
    scene->colorFloats.b = (float)b / 255.0f;
    scene->colorFloats.a = (float)a / 255.0f;
}

// Use the scene's own lights (up to 7) instead of the model's, with a white
// ambient light.
void Scene::SetLightData(SceneData* scene) {
    scene->maxLights = 7;
    scene->currLights = 0;   // (set before the colours: this order keeps the ROM's store order)
    scene->envLight.l.col[0] = 0xFF;
    scene->envLight.l.col[1] = 0xFF;
    scene->envLight.l.col[2] = 0xFF;
    scene->envLight.l.colc[0] = 0xFF;
    scene->envLight.l.colc[1] = 0xFF;
    scene->envLight.l.colc[2] = 0xFF;
    scene->envLight.l.pad1 = 0;
    scene->envLight.l.pad2 = 0;
    scene->envLight.l.dir[0] = 0;
    scene->envLight.l.dir[1] = 0;
    scene->envLight.l.dir[2] = 0;
    scene->envLight.l.pad3 = 0;
    scene->flags = (scene->flags & ~SCENE_0080) | SCENE_8000;
}

// Set how many directional lights the scene may use.
void Scene::SceneSetMaxDynamicDirLights(SceneData* scene, u8 max) {
    if (max < 8) {
        scene->maxLights = max;
    } else {
        CRASH("scenes.cpp, SceneSetMaxDynamicDirLights()", "Max is larger than hardware limit of 7!");
    }
}

// The squared length of a colour (how bright it is).
int Scene::LengthSquared(u8 a, u8 b, u8 c) {
    return SQ((u32)a) + SQ((u32)b) + SQ((u32)c);
}

// Add a directional light to the scene. When all slots are used, it replaces
// the dimmest light at or after slot `start` (if one is dimmer than the new
// light). Returns the slot used, or 0xFFFF.
u16 Scene::addLight(SceneData* scene, u8 unused, float x, float y, float z, u8 red, u8 green, u8 blue, u8 unused2,
                     u16 start) {
    Light* light;
    u16 ret;
    if (scene->currLights >= scene->maxLights) {
        s32 dimmest = -1;
        u32 dimmestLength = LengthSquared(red, green, blue);
        for (s16 i = start; i < (s16)scene->maxLights; i++) {
            light = &scene->DirLights[i];
            u32 length = LengthSquared(light->l.colc[0], light->l.colc[1], light->l.colc[2]);
            if (length < dimmestLength) {
                dimmestLength = length;
                dimmest = i;
            }
        }
        if (dimmest < 0) return 0xFFFF;
        ret = dimmest;
        light = &scene->DirLights[dimmest];
    } else {
        ret = scene->currLights;
        light = &scene->DirLights[scene->currLights++];
    }
    light->l.col[0] = 0;
    light->l.col[1] = 0;
    light->l.col[2] = 0;
    light->l.pad1 = 0;
    light->l.colc[0] = red;
    light->l.colc[1] = green;
    light->l.colc[2] = blue;
    light->l.pad2 = 0;
    light->l.dir[0] = (u8)(x * 120.0f);
    light->l.dir[1] = (u8)(y * 120.0f);
    light->l.dir[2] = (u8)(z * 120.0f);
    light->l.pad3 = 0;
    return ret;
}

// Set the scene's ambient light colour.
void Scene::SetLightColors(SceneData* scene, u8 r, u8 g, u8 b, u8 unused) {
    Light_t* light = &scene->envLight.l;
    light->col[0] = r;
    light->col[1] = g;
    light->col[2] = b;
    light->pad1 = 0;
    light->colc[0] = r;
    light->colc[1] = g;
    light->colc[2] = b;
    light->pad2 = 0;
    light->dir[0] = 0;
    light->dir[1] = 0;
    light->dir[2] = 0;
    light->pad3 = 0;
}

// True if the model has locator `i`.
bool Scene::HasLocator(SceneData* scene, s32 i) {
    if (i >= 8) return false;
    return scene->locators[i] != -1;
}

// The world matrix of locator `i` (crashes if the model doesn't have it).
bool Scene::SceneGetLocatorMtx(SceneData* scene, MtxF_t* mf, s32 i) {
    MtxF_t rot, move, local;
    if (i <= MAX_LOCATORS) {
        if (scene->locators[i] != -1) {
            Borg2Header* material = scene->borg5->dat.borg2p[scene->locators[i]];
            guMtxIdentF(rot);
            Borg2Data* dat = material->dat;
            guRotateRPYF(rot, dat->rot.x * RadInDeg_f, dat->rot.y * RadInDeg_f, dat->rot.z * RadInDeg_f);
            guMtxIdentF(move);
            dat = material->dat;
            move[3][0] = dat->pos.x;
            move[3][1] = dat->pos.y;
            move[3][2] = dat->pos.z;
            guMtxIdentF(*mf);
            some_other_matrix_math(&local, &move, &rot);
            some_other_matrix_math(mf, &material->someMtx, &local);
            // remove the vertex scale, and the 16x position scale
            float scale = material->dat->scale;
            (*mf)[0][0] /= scale;
            (*mf)[1][0] /= scale;
            (*mf)[2][0] /= scale;
            (*mf)[0][1] /= scale;
            (*mf)[1][1] /= scale;
            (*mf)[2][1] /= scale;
            (*mf)[0][2] /= scale;
            (*mf)[1][2] /= scale;
            (*mf)[3][0] *= (float)(1.0 / 16);
            (*mf)[3][1] *= (float)(1.0 / 16);
            (*mf)[2][2] /= scale;
            (*mf)[3][2] *= (float)(1.0 / 16);
            return true;
        }
        return false;   // PORT (U25): as SceneGetLocatorPos
    }
    else CRASH("scene.cpp, SceneGetLocatorMtx()", "Locator is greater than MAX_LOCATORS");
    return false;
}

// The world position of locator `i` (false if the model doesn't have it: PORT U25; the ROM crashed).
bool Scene::SceneGetLocatorPos(SceneData* scene, vec3f* pos, s32 i) {
    if (!scene) CRASH("scene.cpp, SceneGetLocatorPos()", "!pScene");
    if (i <= MAX_LOCATORS) {
        if (scene->locators[i] != -1) {
            Borg2Header* material = scene->borg5->dat.borg2p[scene->locators[i]];
            if (!material) CRASH("scene.cpp, SceneGetLocatorPos()", "!pModel");
            Borg2Data* dat = material->dat;
            guMtxXFMF(material->someMtx, dat->pos.x, dat->pos.y, dat->pos.z, &pos->x, &pos->y, &pos->z);
            pos->x *= (float)(1.0 / 16);
            pos->y *= (float)(1.0 / 16);
            pos->z *= (float)(1.0 / 16);
            return true;
        }
        // (forcing Roog into a fight crashes here)
        // PORT (U25, the spell tour SP-02): an effect anchored on a locator the model doesn't have (Wraith Touch's hit
        // visual asks locator 4 of its target, and no fighter model has one) stopped the game here (the N64's crash
        // screen); now the caller is told the locator is gone (the particle callback stops that emitter) and the game
        // goes on.
        static int sLogged;
        int defined = 0;
        for (int k = 0; k <= MAX_LOCATORS; k++) defined += scene->locators[k] != -1;
        if (sLogged++ < 20) Port_Log("scene: locator %d undefined (the model defines %d): the emitter stops", i, defined);
        return false;
    }
    else CRASH("scene.cpp, SceneGetLocatorPos()", "Locator is greater than MAX_LOCATORS");
    return false;
}

// The world "up" direction of locator `i` (never exactly 0 in any axis).
bool Scene::SceneGetLocatorNorm(SceneData* scene, vec3f* out, s32 i) {
    MtxF_t rot, mf;
    vec3f dir;
    STACK_PAD(dir);
    if (i <= MAX_LOCATORS) {
        if (scene->locators[i] != -1) {
            Borg2Header* material = scene->borg5->dat.borg2p[scene->locators[i]];
            guMtxIdentF(rot);
            Borg2Data* dat = material->dat;
            guRotateRPYF(rot, dat->rot.x * RadInDeg_f, dat->rot.y * RadInDeg_f, dat->rot.z * RadInDeg_f);
            guMtxIdentF(mf);
            some_other_matrix_math(&mf, &material->someMtx, &rot);
            // only the rotation: no position, no vertex scale
            float scale = material->dat->scale;
            mf[3][0] = 0.0;
            mf[3][1] = 0.0;
            mf[3][2] = 0.0;
            mf[0][0] /= scale;
            mf[1][0] /= scale;
            mf[2][0] /= scale;
            mf[0][1] /= scale;
            mf[1][1] /= scale;
            mf[2][1] /= scale;
            mf[0][2] /= scale;
            mf[1][2] /= scale;
            mf[2][2] /= scale;
            dir.x = 0.0;
            dir.y = 1.0f;
            dir.z = 0.0;
            guMtxXFMF(mf, dir.x, dir.y, dir.z, &out->x, &out->y, &out->z);
            if (out->x == 0.0f) out->x = 1.0E-4f;
            if (out->y == 0.0f) out->y = 1.0E-4f;
            if (out->z == 0.0f) out->z = 1.0E-4f;
            return true;
        }
        CRASH("scene.cpp, SceneGetLocatorNorm()", "Locator is undefined");
    }
    else CRASH("scene.cpp, SceneGetLocatorNorm()", "Locator is greater than MAX_LOCATORS");
    return false;
}

// The world "forward" direction of locator `i` (never exactly 0 in any axis).
// (The original reuses SceneGetLocatorNorm's name in the MAX_LOCATORS message.)
bool Scene::SceneGetLocatorAlign(SceneData* scene, vec3f* out, u32 i) {
    MtxF_t rot, mf;
    vec3f dir;
    STACK_PAD(dir);
    if ((int)i <= MAX_LOCATORS) {
        if (scene->locators[i] != -1) {
            Borg2Header* material = scene->borg5->dat.borg2p[scene->locators[i]];
            guMtxIdentF(rot);
            Borg2Data* dat = material->dat;
            guRotateRPYF(rot, dat->rot.x * RadInDeg_f, dat->rot.y * RadInDeg_f, dat->rot.z * RadInDeg_f);
            guMtxIdentF(mf);
            some_other_matrix_math(&mf, &material->someMtx, &rot);
            // only the rotation: no position, no vertex scale
            float scale = material->dat->scale;
            mf[3][0] = 0.0;
            mf[3][1] = 0.0;
            mf[3][2] = 0.0;
            mf[0][0] /= scale;
            mf[1][0] /= scale;
            mf[2][0] /= scale;
            mf[0][1] /= scale;
            mf[1][1] /= scale;
            mf[2][1] /= scale;
            mf[0][2] /= scale;
            mf[1][2] /= scale;
            mf[2][2] /= scale;
            dir.x = 0.0;
            dir.y = 0.0;
            dir.z = -1.0f;
            guMtxXFMF(mf, dir.x, dir.y, dir.z, &out->x, &out->y, &out->z);
            if (out->x == 0.0f) out->x = 1.0E-4f;
            if (out->y == 0.0f) out->y = 1.0E-4f;
            if (out->z == 0.0f) out->z = 1.0E-4f;
            return true;
        }
        CRASH("scene.cpp, SceneGetLocatorAlign()", "Locator is undefined");
    }
    else CRASH("scene.cpp, SceneGetLocatorNorm()", "Locator is greater than MAX_LOCATORS");
    return false;
}

// Set matrix A to a copy of `mf`.
void Scene::CopyMatrixA(SceneData* scene, MtxF_t* mf) {
    COPY(&scene->matrixA, mf);
}

// Set the particle system the scene's emitters use.
void Scene::SetParticleHead(SceneData* scene, ParticleHeadStruct* particles) {
    scene->particleHead = particles;
}

// Set the scene that locator 1 is relative to (unused).
void Scene::SetLocatorScene1(SceneData* scene, SceneData* other) {
    scene->locatorScene1 = other;
}
// Set the scene that locator 2 is relative to (unused).
void Scene::SetLocatorScene2(SceneData* scene, SceneData* other) {
    scene->locatorScene2 = other;
}

// The model's camera: its position, a point it looks at, and its up vector.
// False if the model has no parts.
bool Scene::GetRotate(SceneData* scene, vec3f* posOut, vec3f* aimOut, vec3f* upOut) {
    MtxF_t mf;
    vec3f angles;
    STACK_PAD(angles);
    vec3f in;
    STACK_PAD(in);
    vec3f out;
    STACK_PAD(out);
    Borg5Transform* t = scene->borg5->dat.transforms;
    if (t == NULL) return false;
    posOut->x = t->pos.x;
    posOut->y = t->pos.y;
    posOut->z = t->pos.z;
    // guRotateRPYF takes the first two angles the other way round
    angles.y = t->rot.x;
    angles.x = t->rot.y;
    angles.z = t->rot.z;
    in.x = 0.0;
    in.y = 0.0;
    in.z = 1.0;
    guRotateRPYF(mf, angles.x, angles.y, 0.0);
    MtxXFMF(&out, &mf, &in);
    aimOut->x = posOut->x - out.x;
    aimOut->y = posOut->y - out.y;
    aimOut->z = posOut->z - out.z;
    in.x = 0.0;
    in.y = 1.0;
    in.z = 0.0;
    guRotateRPYF(mf, 0.0, 0.0, angles.z);
    MtxXFMF(&out, &mf, &in);
    upOut->x = out.x;
    upOut->y = out.y;
    upOut->z = out.z;
    return true;
}
