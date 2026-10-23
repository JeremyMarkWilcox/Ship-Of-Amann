// =============================================================================
// World: clouds in the outdoor sky
//
// 55 clouds float on a flat layer around the camera (gCloudData: picture,
// position, alpha, and how cloudy the sky must be to show it). Every frame
// the wind moves them (a cloud that drifts more than 750 units away comes
// back on the other side), they fade in or out depending on how cloudy the
// sky is (gGlobals.cloudsFloat), and the ones in front of the camera are drawn
// as flat 2D pictures, smaller and fainter the farther away they are, and
// fainter in fog.
//
// Used by: the sky code (Init/Free when a map with a sky loads, Render every
// frame for outdoor skies).
//
// ROM: 0x27EC0-0x28710 (Rev 1); yaml name "clouds"
// BUILD: clouds 27ec0
// All 4 functions match.
// Data: gCloudCount, gCloudBorg8, gCloudData and gCloudBorg8Base belong to
//   this file; their definitions wait in src/pending_globals/skyObjects.cpp.
// =============================================================================

#include "world/skyObjects.h"
#include "globals.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "engine/mathN64.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"

#define FILENAME "./src/clouds.cpp"

// Count the clouds, load the three cloud pictures and give each cloud its picture.
void Clouds::Init(void) {
    gGlobals.cloudsFloat = 1.0f;
    gCloudCount = 0;
    if (gCloudData[0].index != CloudTypeEND) {
        do gCloudCount++;
        while (gCloudData[gCloudCount].index != CloudTypeEND);
    }
    for (s32 i = 0; i < 3; i++) {
        switch (i) {
            case 0: gCloudBorg8Base[0] = loadBorg8(BORG8_CloudA); break;
            case 1: gCloudBorg8Base[1] = loadBorg8(BORG8_CloudB); break;
            case 2: gCloudBorg8Base[2] = loadBorg8(BORG8_CloudC); break;
            default: gCloudBorg8Base[i] = NULL; break;
        }
    }
    ALLOCS(gCloudBorg8, gCloudCount * sizeof(Borg8Header*), 226);
    for (s32 i = 0; i < gCloudCount; i++) {
        switch (gCloudData[i].index) {
            case CloudTypeA: gCloudBorg8[i] = gCloudBorg8Base[0]; break;
            case CloudTypeB: gCloudBorg8[i] = gCloudBorg8Base[1]; break;
            case CloudTypeC: gCloudBorg8[i] = gCloudBorg8Base[2]; break;
        }
        // not cloudy enough for this cloud: start invisible
        if (gCloudData[i].threshold > gGlobals.cloudsFloat) gCloudData[i].col.A = 0;
    }
}

// Free the cloud pictures.
void Clouds::Free(void) {
    for (s32 i = 0; i < 3; i++) {
        if (gCloudBorg8Base[i]) {
            FREEQB8(gCloudBorg8Base[i]);
            gCloudBorg8Base[i] = NULL;
        }
    }
    for (s32 i = 0; i < gCloudCount; i++) {
        if (gCloudBorg8[i]) gCloudBorg8[i] = NULL;
    }
    FREE(gCloudBorg8, 281);
}

// Move the clouds with the wind and draw the ones in front of the camera.
// (Matched with six register pins, a last resort: four from outside round 7, two more
// later; 58 differing lines in plain C++. See STUCK.md.)
Gfx* Clouds::Render(Gfx* g) {
    Camera_struct* camera = &gGlobals.gameVars.camera;
    if (camera == NULL) return g;
    if (gGlobals.sky.Type != SkyTypeOutdoor) return g;

    CalcWind();
    // (The padding copies the game's compiler, which gives every local struct
    // its own 64-byte stack slot.)
    vec3f flatDir;  // the camera's direction on the ground
    STACK_PAD(flatDir);
    vec3f camDir;
    STACK_PAD(camDir);
    vec3f toCloud;
    STACK_PAD(toCloud);
    vec2f toCloud2D;
    STACK_PAD(toCloud2D);
    // written this way to match the original: flatDir filled before camDir
    flatDir.x = camera->rotationXZ.x;
    flatDir.y = 0.0f;
    flatDir.z = camera->rotationXZ.y;
    camDir.x = camera->rotation.x;
    camDir.y = camera->rotation.y;
    camDir.z = camera->rotation.z;
    float camX = flatDir.x;
    float camZ = flatDir.z;
    float camFlatLength = _sqrtf(SQ(camDir.x) + SQ(camDir.z));
    float camY = camDir.y;
    RSPFUNC6(g);

    for (s32 i = 0; i < gCloudCount; i++) {
        // direction and distance from the camera to the cloud
        toCloud.y = 0.0f;
        toCloud.x = -gCloudData[i].v3.x;
        toCloud.z = -gCloudData[i].v3.z;
        float distance = Vec3Normalize(&toCloud);
        toCloud2D.x = toCloud.x;
        toCloud2D.y = toCloud.z;
        float scale = 1.0f - distance / 750.0f;  // 1 at the camera, 0 at the edge
        Vec2Normalize(&toCloud2D);
        // where it is on screen, and whether it is in front of the camera
        // Last resort (register pins): the original keeps the direction's x in $f10 and inFront's
        // first product in $f8 (plain C++ gives both $f8, so the products come in another order).
        register float dx asm("$f10") = toCloud2D.x;
        float screenX = (dx * camX - toCloud2D.y * camZ) * 300.0f + 160.0f;
        register float inFrontX asm("$f8") = dx * camZ;
        float inFront = inFrontX + toCloud2D.y * camX;
        // Last resort (register pins; plain form: flatLength = sqrt, alpha = A * fog * 1.5, screenY from
        // flatLength * camY + toCloud.y * camFlatLength): they keep the original's copy of the sqrt result,
        // the camFlatLength reload, the alpha product and the screenY sum in its registers.
        register float flatLength asm("$f10") = _sqrtf(SQ(toCloud.x) + SQ(toCloud.z));
        register float cameraFlat asm("$f0") = camFlatLength;
        // first the part of the cloud hidden by fog, then what is left (A * fog in float, then * 1.5 in double)
        register float alphaStep asm("$f2") = gGlobals.gameVars.weather.fogTime;
        alphaStep = (float)gCloudData[i].col.A * alphaStep;
        double alphaWide = alphaStep;
        alphaWide *= 1.5;
        float alpha = alphaWide;
        // written this way to match the original: the four products in the original's order
        float p3 = flatLength * cameraFlat;
        float p1 = flatLength * camY;
        float p2 = toCloud.y * cameraFlat;
        float p4 = toCloud.y * camY;
        register float verticalSum asm("$f4") = p1 + p2;
        float screenY = verticalSum * 300.0f + 120.0f;
        float aboveHorizon = p3 - p4;
        if (alpha > gCloudData[i].col.A) alpha = gCloudData[i].col.A;
        else if (alpha < 0.0f) alpha = 0.0f;
        alpha = (gCloudData[i].col.A - alpha) * _sqrtf(scale);
        screenY -= scale * 240.0f;  // nearer clouds sit lower
        // the picture's top left corner
        screenX -= gCloudBorg8[i]->dat.Width * scale * 0.5f;
        screenY -= gCloudBorg8[i]->dat.Height * scale * 0.5f;
        if (inFront > 0.0f && aboveHorizon > 0.0f) {
            g = Borg8_DrawSimple(g, gCloudBorg8[i], screenX, screenY, scale + 0.2, scale + 0.2,
                                 gCloudColor.R, gCloudColor.G, gCloudColor.B, alpha);
        }
    }
    return g;
}

// Move the clouds with the wind, and fade each in or out with the cloudiness.
void Clouds::CalcWind(void) {
    for (s32 i = 0; i < gCloudCount; i++) {
        gCloudData[i].v3.x += TerrainPointer->windVelocity.x * 4.0f;
        gCloudData[i].v3.z += TerrainPointer->windVelocity.z * 4.0f;
        // blown too far away: come back on the other side
        if (_sqrtf(SQ(gCloudData[i].v3.x) + SQ(gCloudData[i].v3.z)) > 750.0f) {
            gCloudData[i].v3.x = TerrainPointer->windVelocity.x * 4.0f - gCloudData[i].v3.x;
            gCloudData[i].v3.z = TerrainPointer->windVelocity.z * 4.0f - gCloudData[i].v3.z;
        }
        if (gCloudData[i].threshold > gGlobals.cloudsFloat && gCloudData[i].col.A != 0) {
            if (gCloudData[i].col.A >= 2) gCloudData[i].col.A--;
            else gCloudData[i].col.A = 0;
        } else if (gCloudData[i].threshold <= gGlobals.cloudsFloat) {
            if (gCloudData[i].col.A < 255) {
                if (gCloudData[i].col.A < 254) gCloudData[i].col.A++;
                else gCloudData[i].col.A = 255;
            }
        }
    }
}
