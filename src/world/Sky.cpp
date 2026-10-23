// =============================================================================
// World: the sky background
//
// gGlobals.sky.Type says what is drawn behind the world: nothing (type 1),
// a dark plain background (type 2), the outdoor sky (type 3) or an outdoor
// light without a visible sky (type 4).
// The outdoor sky's colours come from small "day" pictures (12 x 37 colours):
// each column is a time of day (12 steps), the first 32 rows are the sky
// from top to horizon, and rows 32-36 hold the light colours for the world
// (main, sky, fog, clouds, sun). Changing the day picture fades between the
// old one (obj4) and the new one (obj10) over time (gray, grayDelta).
// Every frame RenderSky works out these colours for the current time,
// draws the sky as a gradient of horizontal lines, adds lightning flashes
// with thunder in storms, and fades the brightness (brightness towards brightnessTarget).
//
// Used by: the zone engine (maps), weather (rain darkens the sky), combat.
//
// ROM: 0x1CB10-0x1EB40 (Rev 1); yaml name "sky"
// Data: sResetColorFlag and sStormTimer belong to this file; their
//   definitions wait in src/pending_globals/sky.cpp.
// BUILD: sky 1cb10
// All 17 functions match.
// =============================================================================

#include "world/sky.h"
#include "globals.h"
#include "engine/heapN64.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"
#include "audio/SFX.h"
#include "engine/crash.h"
#include "world/world.h"

#define FILENAME "./src/sky.cpp"

// The colour as one word (the old Color32 was a union with u32 W).
#define COLOR_WORD(c) (*(u32*)&(c))

// The size of a number (written this way in the original: x > 0 ? x : -x).
#define ABS(x) ((x) > 0.0f ? (x) : -(x))

// Turn a colour into a vector of 0-1 floats.
static inline void ColorToVec3(vec3f* v, u8 r, u8 g, u8 b) {
    v->x = r / 255.0f;
    v->y = g / 255.0f;
    v->z = b / 255.0f;
}

// out = a moved t of the way towards b.
static inline void Vec3Lerp(vec3f* out, vec3f* a, vec3f* b, float t) {
    out->x = a->x - (a->x - b->x) * t;
    out->y = a->y - (a->y - b->y) * t;
    out->z = a->z - (a->z - b->z) * t;
}

// Set a colour (stored alpha first, like the original).
#define SET_COLOR(c, r, g, b, a)     (c).A = (a);                     (c).B = (b);                     (c).G = (g);                     (c).R = (r)

// Clear a day picture slot.
void Sky::ResetSubstruct(SkySubstruct* sub) {
    sub->type = 0;
    sub->Borg8 = NULL;
    sub->Bitmap = NULL;
}

// Free a day picture slot.
void Sky::FreeSubstruct(SkySubstruct* sub) {
    if (sub->Borg8) borg8_free(sub->Borg8);
    ResetSubstruct(sub);
}

// Load day picture `type` (1-8) into a slot, if it isn't there already.
void Sky::loadDay(SkySubstruct* sub, s16 type) {
    u32 dayPictures[] = {0,
                         BORG8_SkyGradient0, BORG8_SkyGradient1, BORG8_SkyGradient2, BORG8_SkyGradient3,
                         BORG8_SkyGradient4, BORG8_SkyGradient5, BORG8_SkyGradient6, BORG8_SkyGradient7};
    STACK_PAD(dayPictures);
    if (type != sub->type) {
        FreeSubstruct(sub);
        sub->type = type;
        sub->Borg8 = loadBorg8(dayPictures[type]);
        sub->Bitmap = (Color32*)sub->Borg8->dat.offset;
    }
}

// Make room for one gradient colour per screen line.
void Sky::AllocGradient(void) {
    SkyStruct* sky = &gGlobals.sky;
    if (!sky->gradient) ALLOCS(sky->gradient, Graphics::GetVRes() << 2, 137);
}

// Free the gradient and both day pictures.
void Sky::Free(void) {
    SkyStruct* sky = &gGlobals.sky;
    FREEPTR(sky->gradient, 153);
    FreeSubstruct(&sky->obj4);
    FreeSubstruct(&sky->obj10);
}

// Set up the sky: nothing loaded, full brightness, plain background.
void Sky::Reset(void) {
    SkyStruct* sky = &gGlobals.sky;
    sky->gradient = NULL;
    sky->brightnessStep = 0.0f;
    sky->brightness = 1.0f;
    sky->brightnessTarget = 1.0f;
    ResetSubstruct(&sky->obj4);
    ResetSubstruct(&sky->obj10);
    SetBackgroundType(SkyType2, 0, 0.0f);
}

// (unused) Set the plain background and free the sky.
void SetPlainBackground(void) {
    Sky::SetBackgroundType(SkyType2, 0, 0.0f);
    Sky::Free();
}

// out = a blended towards b by t, per component.
static inline void GradLerp(vec3f* out, vec3f* a, vec3f* b, float t) {
    out->x = a->x - (a->x - b->x) * t;
    out->y = a->y - (a->y - b->y) * t;
    out->z = a->z - (a->z - b->z) * t;
}

// Fill `grad` with the sky colour of each screen line above the horizon
// (`vert` lines from the bottom of 200), for the time of day `time` (0-1),
// blended towards the new day picture by `gray`, brightened by `bright` and
// faded into the fog colour. Returns the number of lines filled.
// The original's stack layout: the fog colour as a vec3f, then vec3f c[3][3][3] ([column x0 /
// between / x1][row y0 / between / y1][day / blend / new day]); the values are computed into
// locals first and stored into the array afterwards. Matched in several rounds (decomp-permuter,
// an outside round's x1 shape, then the idx22 variant); how each
// shape was found: the maintainers' notes on GenerateGradient (not in this repository).
// written this way to match the original: fy/fx declared before `first` (spill slot order), the
// column computed in the loop after y0, the 4 picture indices shared by both pictures, the index
// math in the ROM's order (y1 before x0), the loads interleaved with their blends, x1 converted
// after the c00 pointer, idx22 (y1 row first) after the b02 load.
int Sky::GenerateGradient(Color32* day, Color32* newDay, float vert, float time, float gray,
                                                Color32* grad, float bright) {
    vec3f fogCol;      // the fog colour, already scaled by the fog amount
    STACK_PAD(fogCol);
    vec3f c[3][3][3];  // [column x0 / between / x1][row y0 / between / y1][day / blend / new day]
    STACK_PAD(c);
    float fog = gGlobals.gameVars.weather.fogTime * 2;
    float fy, fx;
    CIEL(fog, 1.0f);
    fogCol.x = gFogColor.R / 255.0f * fog;
    fogCol.y = gFogColor.G / 255.0f * fog;
    fogCol.z = gFogColor.B / 255.0f * fog;
    s16 lines = 200 - (s32)vert;
    if (lines < 0) return 0;
    if (lines > 199) lines = 199;
    s32 first = (s16)(200 - lines);
    if (first < 0) first = 0;
    for (s16 i = 0; i < lines; i++) {
        float row = ((float)(i + first) / 200.0f) * 31.0f;
        s16 y0 = (s32)row;
        float column = time * 12.0f;
        s16 y1 = y0 + 1;
        s16 x0 = (s16)(s32)column % 12;   // float -> int -> s16 before the %, as the ROM converts
        // written this way to match the original: x1 is kept shifted up by 16 and only shifted back down
        // (the conversion to s16) after the c00 pointer is made, where the original converts it
        s32 x1High = (s32)((u32)(s16)((x0 + 1) % 12) << 16);
        fy = row - y0;
        fx = column - x0;
        // byte offsets of the 4 picture colours, shared by both pictures (written this way to match the original: base + offset adds)
        s32 idx00 = y0 * 12 + x0;
        Color32* c00 = (Color32*)((u8*)day + (idx00 << 2));
        s32 x1 = x1High >> 16;
        s32 idx20 = y0 * 12 + x1;
        float r00_0 = c00->R / 255.0f;
        float g00_0 = c00->G / 255.0f;
        float b00_0 = c00->B / 255.0f;
        s32 idx02 = y1 * 12 + x0;
        float r02_0 = ((Color32*)((u8*)day + (idx02 << 2)))->R / 255.0f;
        float r20_0 = ((Color32*)((u8*)day + (idx20 << 2)))->R / 255.0f;
        float r01_0 = r00_0 - (r00_0 - r02_0) * fy;
        float g02_0 = ((Color32*)((u8*)day + (idx02 << 2)))->G / 255.0f;
        float g01_0 = g00_0 - (g00_0 - g02_0) * fy;
        float b02_0 = ((Color32*)((u8*)day + (idx02 << 2)))->B / 255.0f;
        s32 idx22 = y1 * 12 + x1;
        float r22_0 = ((Color32*)((u8*)day + (idx22 << 2)))->R / 255.0f;
        float b01_0 = b00_0 - (b00_0 - b02_0) * fy;
        float r21_0 = r20_0 - (r20_0 - r22_0) * fy;
        float g20_0 = ((Color32*)((u8*)day + (idx20 << 2)))->G / 255.0f;
        float g22_0 = ((Color32*)((u8*)day + (idx22 << 2)))->G / 255.0f;
        float g21_0 = g20_0 - (g20_0 - g22_0) * fy;
        float b20_0 = ((Color32*)((u8*)day + (idx20 << 2)))->B / 255.0f;
        float b22_0 = ((Color32*)((u8*)day + (idx22 << 2)))->B / 255.0f;
        float b21_0 = b20_0 - (b20_0 - b22_0) * fy;
        float r11_0 = r01_0 - (r01_0 - r21_0) * fx;
        float g11_0 = g01_0 - (g01_0 - g21_0) * fx;
        float b11_0 = b01_0 - (b01_0 - b21_0) * fx;
        c[0][0][0].x = r00_0; c[0][0][0].y = g00_0; c[0][0][0].z = b00_0;
        c[0][2][0].x = r02_0; c[0][2][0].y = g02_0; c[0][2][0].z = b02_0;
        c[2][0][0].x = r20_0; c[2][0][0].y = g20_0; c[2][0][0].z = b20_0;
        c[2][2][0].x = r22_0; c[2][2][0].y = g22_0; c[2][2][0].z = b22_0;
        c[0][1][0].x = r01_0; c[0][1][0].y = g01_0; c[0][1][0].z = b01_0;
        c[2][1][0].x = r21_0; c[2][1][0].y = g21_0; c[2][1][0].z = b21_0;
        c[1][1][0].x = r11_0; c[1][1][0].y = g11_0; c[1][1][0].z = b11_0;
        if (gray > 0.0f) {
            float r00_2 = ((Color32*)((u8*)newDay + (idx00 << 2)))->R / 255.0f;
            float g00_2 = ((Color32*)((u8*)newDay + (idx00 << 2)))->G / 255.0f;
            float r02_2 = ((Color32*)((u8*)newDay + (idx02 << 2)))->R / 255.0f;
            float b00_2 = ((Color32*)((u8*)newDay + (idx00 << 2)))->B / 255.0f;
            float r01_2 = r00_2 - (r00_2 - r02_2) * fy;
            float r20_2 = ((Color32*)((u8*)newDay + (idx20 << 2)))->R / 255.0f;
            float g02_2 = ((Color32*)((u8*)newDay + (idx02 << 2)))->G / 255.0f;
            float g01_2 = g00_2 - (g00_2 - g02_2) * fy;
            float b02_2 = ((Color32*)((u8*)newDay + (idx02 << 2)))->B / 255.0f;
            float b01_2 = b00_2 - (b00_2 - b02_2) * fy;
            float r22_2 = ((Color32*)((u8*)newDay + (idx22 << 2)))->R / 255.0f;
            float r21_2 = r20_2 - (r20_2 - r22_2) * fy;
            float g20_2 = ((Color32*)((u8*)newDay + (idx20 << 2)))->G / 255.0f;
            float g22_2 = ((Color32*)((u8*)newDay + (idx22 << 2)))->G / 255.0f;
            float b20_2 = ((Color32*)((u8*)newDay + (idx20 << 2)))->B / 255.0f;
            float b22_2 = ((Color32*)((u8*)newDay + (idx22 << 2)))->B / 255.0f;
            float g21_2 = g20_2 - (g20_2 - g22_2) * fy;
            float b21_2 = b20_2 - (b20_2 - b22_2) * fy;
            float r11_2 = r01_2 - (r01_2 - r21_2) * fx;
            float g11_2 = g01_2 - (g01_2 - g21_2) * fx;
            float b11_2 = b01_2 - (b01_2 - b21_2) * fx;
            c[0][0][2].x = r00_2; c[0][0][2].y = g00_2; c[0][0][2].z = b00_2;
            c[2][0][2].x = r20_2; c[2][0][2].y = g20_2; c[2][0][2].z = b20_2;
            c[0][2][2].x = r02_2; c[0][2][2].y = g02_2; c[0][2][2].z = b02_2;
            c[2][2][2].x = r22_2; c[2][2][2].y = g22_2; c[2][2][2].z = b22_2;
            c[0][1][2].x = r01_2; c[0][1][2].y = g01_2; c[0][1][2].z = b01_2;
            c[2][1][2].x = r21_2; c[2][1][2].y = g21_2; c[2][1][2].z = b21_2;
            c[1][1][2].x = r11_2; c[1][1][2].y = g11_2; c[1][1][2].z = b11_2;
            GradLerp(&c[1][1][1], &c[1][1][0], &c[1][1][2], gray);
            c[1][1][0] = c[1][1][1];
        }
        if (bright != 0.0f || fog != 0.0f) {
            if (bright != 0.0f) {
                c[1][1][0].x += bright;
                c[1][1][0].y += bright;
                c[1][1][0].z += bright;
            }
            if (fog != 0.0f) {
                c[1][1][0].x -= (c[1][1][0].x - fogCol.x) * fog;
                c[1][1][0].y -= (c[1][1][0].y - fogCol.y) * fog;
                c[1][1][0].z -= (c[1][1][0].z - fogCol.z) * fog;
            }
            FLOOR(c[1][1][0].x, 0.0f);
            FLOOR(c[1][1][0].y, 0.0f);
            FLOOR(c[1][1][0].z, 0.0f);
            CIEL(c[1][1][0].x, 1.0f);
            CIEL(c[1][1][0].y, 1.0f);
            CIEL(c[1][1][0].z, 1.0f);
        }
        if (gGlobals.brightness < 1.0f) Vec3Scale(&c[1][1][0], gGlobals.brightness);
        if (gGlobals.sky.brightness < 1.0f) Vec3Scale(&c[1][1][0], gGlobals.sky.brightness);
        grad[i].R = c[1][1][0].x * 255.0f;
        grad[i].G = c[1][1][0].y * 255.0f;
        grad[i].B = c[1][1][0].z * 255.0f;
    }
    return lines;
}

// Work out light colour row `row` (32-36) of the day pictures for the time
// of day `time` (0-1), blended towards the new day picture by `gray`.
void Sky::GenerateSky(Color32* day, Color32* newDay, float time, float gray, s16 row, vec3f* out) {
    vec3f a;
    STACK_PAD(a);
    vec3f b;
    STACK_PAD(b);
    vec3f dayColor;
    STACK_PAD(dayColor);
    vec3f newColor;
    STACK_PAD(newColor);

    float column = time * 12.0f;
    s16 x0 = (s16)(s32)column % 12;   // float -> int -> s16 before the %, as the ROM converts
    // (written this way to match the original: a pointer to each colour; it decides the order of the address sums)
    Color32* left = &day[row * 12 + x0];
    ColorToVec3(&a, left->R, left->G, left->B);
    s16 x1 = (x0 + 1) % 12;
    float fx = column - x0;
    Color32* right = &day[row * 12 + x1];
    ColorToVec3(&b, right->R, right->G, right->B);
    Vec3Lerp(&dayColor, &a, &b, fx);
    if (gray > 0.0f) {
        if (!newDay) CRASH("GenerateSky", "No Transition Sky to load from");
        Color32* newLeft = &newDay[row * 12 + x0];
        ColorToVec3(&a, newLeft->R, newLeft->G, newLeft->B);
        Color32* newRight = &newDay[row * 12 + x1];
        ColorToVec3(&b, newRight->R, newRight->G, newRight->B);
        Vec3Lerp(&newColor, &a, &b, fx);
        Vec3Lerp(&a, &dayColor, &newColor, gray);
    } else {
        a = dayColor;
    }
    out->x = a.x;
    out->y = a.y;
    out->z = a.z;
}

// Work out the light colours for the world (main, sky, fog, clouds, sun);
// `extra` brightens the main and sky colours (lens flare glare).
void Sky::SetColors(Color32* day, Color32* newDay, float time, float gray, Color32* mainTint,
                    Color32* skyTint, Color32* fogTint, Color32* cloudTint, Color32* sunTint,
                    float extra) {
    vec3f mainCol;
    STACK_PAD(mainCol);
    vec3f skyCol;
    STACK_PAD(skyCol);
    vec3f fogCol;
    STACK_PAD(fogCol);
    vec3f cloudCol;
    STACK_PAD(cloudCol);
    vec3f sunCol;
    STACK_PAD(sunCol);
    vec3f mainRes;
    STACK_PAD(mainRes);
    vec3f skyRes;
    STACK_PAD(skyRes);

    GenerateSky(day, newDay, time, gray, 32, &mainCol);
    GenerateSky(day, newDay, time, gray, 33, &skyCol);
    GenerateSky(day, newDay, time, gray, 34, &fogCol);
    GenerateSky(day, newDay, time, gray, 35, &cloudCol);
    GenerateSky(day, newDay, time, gray, 36, &sunCol);
    float mainLight = mainCol.x * 0.65 + 0.15 + extra;
    float skyLight = mainCol.y * 0.65 + 0.15 + extra;
    Vec3Scale(&mainCol, gGlobals.brightness);
    Vec3Scale(&skyCol, gGlobals.brightness);
    Vec3Scale(&fogCol, gGlobals.brightness);
    Vec3Scale(&cloudCol, gGlobals.brightness);
    Vec3Scale(&sunCol, gGlobals.brightness);
    mainLight *= gGlobals.brightness;
    skyLight *= gGlobals.brightness;
    Vec3Scale(&mainCol, gGlobals.sky.brightness);
    Vec3Scale(&skyCol, gGlobals.sky.brightness);
    Vec3Scale(&fogCol, gGlobals.sky.brightness);
    Vec3Scale(&cloudCol, gGlobals.sky.brightness);
    Vec3Scale(&sunCol, gGlobals.sky.brightness);
    float skyPart = gGlobals.brightness * 0.2 * gGlobals.sky.brightness;
    mainLight *= gGlobals.sky.brightness;
    skyLight *= gGlobals.sky.brightness;
    mainRes.x = skyCol.x * skyPart + mainLight;
    mainRes.y = skyCol.y * skyPart + mainLight;
    mainRes.z = skyCol.z * skyPart + mainLight;
    CLAMP(mainRes.x, 0.0f, 1.0f);
    CLAMP(mainRes.y, 0.0f, 1.0f);
    CLAMP(mainRes.z, 0.0f, 1.0f);
    V3ToRGB(mainTint, mainRes);
    mainTint->A = 255;
    skyRes.x = skyCol.x * skyPart + skyLight;
    skyRes.y = skyCol.y * skyPart + skyLight;
    skyRes.z = skyCol.z * skyPart + skyLight;
    CLAMP(skyRes.x, 0.0f, 1.0f);
    CLAMP(skyRes.y, 0.0f, 1.0f);
    CLAMP(skyRes.z, 0.0f, 1.0f);
    V3ToRGB(skyTint, skyRes);
    skyTint->A = 255;
    V3ToRGB(fogTint, fogCol);
    fogTint->A = 255;
    V3ToRGB(cloudTint, cloudCol);
    cloudTint->A = 255;
    V3ToRGB(sunTint, sunCol);
    sunTint->A = 255;
}

// Clear one gradient colour per screen line.
void Sky::ResetGradient(Color32* c) {
    for (s16 i = 0; i < Graphics::GetVRes(); i++) {
        COLOR_WORD(*c) = 0;
        c++;
    }
}

// Draw the top `lines` screen lines in the gradient's colours.
Gfx* Sky::RenderGradient(Gfx* g, Color32* cols, u16 lines) {
    for (u16 i = 0; i < lines; i++)
        g = DrawRectangle(g, 0, i, SCREEN_WIDTH, i + 1, cols[i].R, cols[i].G, cols[i].B, cols[i].A);
    return g;
}

// Draw the sky for this frame and update the fades (`delta`: frames passed).
Gfx* Sky::RenderSky(Gfx* gfx, s16 delta) {
    register Gfx* g IN_REG("$19") = gfx;   // register pin: the ROM keeps g in $s3 (found by pintest)
    vec3f camDir;
    STACK_PAD(camDir);
    float thunder = 0.0f;
    SkyStruct* sky = &gGlobals.sky;

    sStormTimer = (sStormTimer + 1) % 20;
    RSPFUNC5(g);
    SET_COLOR(sky->colors[0], 255, 255, 255, 255);  // main
    SET_COLOR(sky->colors[1], 255, 255, 255, 255);  // sky
    SET_COLOR(sky->colors[2], 255, 255, 255, 255);  // fog
    if (sResetColorFlag) {
        if (sky->Type == SkyTypeOutdoor || sky->Type == SkyType4) sResetColorFlag = false;
        ClearColors();
    }
    switch (sky->Type) {
        case SkyType1:
            break;
        case SkyType2:
            g = DrawRectangle(g, FULL_SCREENSPACE, 0, 0, 0, 0);
            SET_COLOR(sky->colors[0], 0x60, 0x60, 0x60, 0x60);
            SET_COLOR(sky->colors[1], 0x60, 0x60, 0x60, 0x60);
            SET_COLOR(sky->colors[2], 0, 0, 0, 0);
            break;
        case SkyTypeOutdoor: {
            float time = World::get_timeofDay_float(TerrainPointer);
            float zero = 0.0f;
            // a lightning flash and thunder, now and then in storms
            if (TerrainPointer->ThunderFloat > zero) thunder = RAND.GetFloatRange(zero, 1.0f);
            if (thunder < TerrainPointer->ThunderFloat * 0.25 && sStormTimer == 0) {
                g = DrawRectangle(g, FULL_SCREENSPACE, 255, 255, 255, 0);
                SetColors(sky->obj4.Bitmap, sky->obj10.Bitmap, time, sky->gray, &sky->colors[0],
                          &sky->colors[1], &sky->colors[2], &sky->colors[3], &sky->colors[4],
                          -sky->lensFlareVal * 0.5);
                SET_COLOR(sky->colors[0], 255, 255, 255, 255);
                SET_COLOR(sky->colors[1], 255, 255, 255, 255);
                switch (RAND.func(0, 3)) {
                    case 0: PLAYSFX(BORG12_Thunder1, zero, gGlobals.VolSFX, 240, 0); break;
                    case 1: PLAYSFX(BORG12_Thunder2, zero, gGlobals.VolSFX, 360, 0); break;
                    case 2: PLAYSFX(BORG12_Thunder3, zero, gGlobals.VolSFX, 420, 0); break;
                    case 3: PLAYSFX(BORG12_Thunder4, zero, gGlobals.VolSFX, 360, 0); break;
                }
                break;
            }
            // the sky gradient down to the horizon (which moves with the camera's pitch)
            Vec3Sub(&camDir, &gCamera.pos, &gCamera.aim);
            Vec3Normalize(&camDir);
            SetColors(sky->obj4.Bitmap, sky->obj10.Bitmap, time, sky->gray, &sky->colors[0],
                      &sky->colors[1], &sky->colors[2], &sky->colors[3], &sky->colors[4],
                      -sky->lensFlareVal * 0.5);
            s32 lines = GenerateGradient(sky->obj4.Bitmap, sky->obj10.Bitmap,
                                         __sinf(camDir.y) * Graphics::GetVRes(), time, sky->gray,
                                         sky->gradient, sky->lensFlareVal);
            g = RenderGradient(g, sky->gradient, lines);
            if (lines == 0) goto black;
            // below the horizon: the last gradient colour
            g = DrawRectangle(g, 0, lines - 1, SCREEN_WIDTH, SCREEN_HEIGHT, sky->gradient[lines - 1].R,
                              sky->gradient[lines - 1].G, sky->gradient[lines - 1].B,
                              sky->gradient[lines - 1].A);
            break;
        }
        case SkyType4:
            SetColors(sky->obj4.Bitmap, sky->obj10.Bitmap, World::get_timeofDay_float(TerrainPointer),
                      sky->gray, &sky->colors[0], &sky->colors[1], &sky->colors[2], &sky->colors[3],
                      &sky->colors[4], -sky->lensFlareVal * 0.5);
        black:
            g = DrawRectangle(g, FULL_SCREENSPACE, 0, 0, 0, 0);
            break;
    }

    // fade between the old and the new day picture
    sky->gray += sky->grayDelta * delta;
    if (sky->gray >= 1.0f) {
        s16 next = sky->obj10.type;
        sky->gray = 0.0f;
        sky->grayDelta = 0.0f;
        FreeSubstruct(&sky->obj4);
        FreeSubstruct(&sky->obj10);
        loadDay(&sky->obj4, next);
    }
    // fade the brightness towards brightnessTarget
    if (sky->brightnessStep != 0.0f) {
        float left = ABS(gGlobals.sky.brightnessTarget - gGlobals.sky.brightness);
        if (ABS(sky->brightnessStep * delta) < left) {
            sky->brightness += sky->brightnessStep * delta;
        } else {
            sky->brightnessStep = 0.0f;
            sky->brightness = sky->brightnessTarget;
        }
    }
    return g;
}

// Start fading the brightness to `target` over `time` frames.
void Sky::Set2Floats(float target, float time) {
    SkyStruct* sky = &gGlobals.sky;
    sky->brightnessTarget = target;
    sky->brightnessStep = (target - sky->brightness) / time;
}

// Change the background (and for outdoor skies, the day picture `obj`,
// fading to it over `fadeTime` frames if possible).
void Sky::SetBackgroundType(s16 type, s16 obj, float fadeTime) {
    SkyStruct* sky = &gGlobals.sky;
    sky->gray = 0.0f;
    sky->grayDelta = 0.0f;
    if (type != sky->Type || obj != sky->obj4.type) {
        switch (type) {
            default:  // (the debug game stops here: "Invalid Sky Type")
            case SkyType1:
            case SkyType2:
                Free();
                break;
            case SkyTypeOutdoor:
            case SkyType4:
                AllocGradient();
                // a new sky (or no time to fade): show the new picture at once
                if (fadeTime <= 0.0f || sky->obj4.type == 0 || (type == SkyType4 && sky->Type != SkyType4)
                    || (type == SkyTypeOutdoor && sky->Type != SkyTypeOutdoor)) {
                    loadDay(&sky->obj4, obj);
                    FreeSubstruct(&sky->obj10);
                } else {
                    loadDay(&sky->obj10, obj);
                    sky->grayDelta = 1.0f / fadeTime;
                }
                break;
        }
        sky->Type = type;
    }
}

// Clear the main, sky and fog colours.
void Sky::ClearColors(void) {
    SkyStruct* sky = &gGlobals.sky;
    COLOR_WORD(sky->colors[0]) = 0;  // main
    COLOR_WORD(sky->colors[1]) = 0;  // sky
    COLOR_WORD(sky->colors[2]) = 0;  // fog
}

// Clear the colours, and keep them clear until an outdoor sky sets them.
void Sky::ResetColors(void) {
    ClearColors();
    sResetColorFlag = true;
}
