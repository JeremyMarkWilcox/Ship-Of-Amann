// =============================================================================
// World: the sun, the moon and the stars
//
// skyobjectStructs lists every object in the night and day sky: about ninety
// stars at fixed places, the sun and the moon. Each has a picture (the moon's
// depends on its phase, waxing or waning), a size and a place given as two
// angles: pos.x goes round with the time of day, pos.y is the direction.
// Each frame Render moves the sun and the moon with the clock, turns every
// object into a screen position for the camera's direction, fades it with the
// fog, hides the stars by day, makes them twinkle, and tells the lens flare
// where the sun is. The sun's and moon's directions also go to
// gGlobals.SunPos / MoonPos (for the lighting).
//
// Used by: the zone engine and the sky (outdoor maps).
//
// ROM: 0x29F10-0x2AE40 (Rev 1); yaml name "skyobjects"
// Data: skyobjectStructs, the picture lists and the sun/moon pointers belong to
//   this file; their definitions wait in src/pending_globals/skyObjects.cpp.
// BUILD: skyobjects 29f10
// All 6 functions match.
// =============================================================================

#include "globals.h"
#include "world/skyObjects.h"
#include "world/sky.h"
#include "world/world.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "engine/mathN64.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"

#define FILENAME "./src/skyobjects.cpp"

// Degrees to radians, as a float (mathN64.h's dtor is a double).
#define DTOR_F 0.017453f

// The stars' size once loaded
#define STAR_SCALE 0.19f

// Load the pictures and find the sun and the moon in the list.
void Skyobjects::Init(void) {
    Calendar cal;
    STACK_PAD(cal);

    for (gSkyobjectsCount = 0; skyobjectStructs[gSkyobjectsCount].index != SkyObjEND; gSkyobjectsCount++);
    // one picture for each kind of object
    for (int i = 0; i < 3; i++) {
        switch (i) {
            case SkyObj_Sun:
                sSkyObjBss[0] = loadBorg8(BORG8_SkyObjSun);
                break;
            case SkyObj_Moon: {
                moon_phase = TerrainPointer->moonPhases;
                World::GetCalendarDate(TerrainPointer, &cal);
                u8 waning = (cal.week & 3) >> 1;
                switch (moon_phase) {
                    case 0:
                        sSkyObjBss[1] = loadBorg8(BORG8_MoonNew);
                        break;
                    case 1:
                        if (waning) sSkyObjBss[1] = loadBorg8(BORG8_MoonWanCrest);
                        else sSkyObjBss[1] = loadBorg8(BORG8_MoonWaxCrest);
                        break;
                    case 2:
                        if (waning) sSkyObjBss[1] = loadBorg8(BORG8_MoonQuarter3);
                        else sSkyObjBss[1] = loadBorg8(BORG8_MoonQuarter1);
                        break;
                    case 3:
                        sSkyObjBss[1] = loadBorg8(BORG8_MoonFull);
                        break;
                }
                break;
            }
            case SkyObj_Star:
                sSkyObjBss[2] = loadBorg8(BORG8_SkyObjStar);
                break;
            default:
                sSkyObjBss[i] = NULL;
        }
    }
    // each object's picture
    ALLOCS(skyobjects_borg8, gSkyobjectsCount * sizeof(Borg8Header*), 243);
    for (int i = 0; i < gSkyobjectsCount; i++) {
        switch (skyobjectStructs[i].index) {
            case SkyObj_Sun:
                gSunObjP = &skyobjectStructs[i];
                skyobjects_borg8[i] = sSkyObjBss[0];
                break;
            case SkyObj_Moon:
                gMoonBorg8 = sSkyObjBss[1];
                gMoonObjP = &skyobjectStructs[i];
                gSkyObjectMoonIndex = i;
                skyobjects_borg8[i] = sSkyObjBss[1];
                break;
            case SkyObj_Star:
                skyobjectStructs[i].scale = STAR_SCALE;
                skyobjects_borg8[i] = sSkyObjBss[2];
                break;
        }
    }
    gGlobals.SunPos.x = gGlobals.SunPos.y = gGlobals.SunPos.z = 0.0f;
    gGlobals.MoonPos.x = gGlobals.MoonPos.y = gGlobals.MoonPos.z = 0.0f;
}

// Free the pictures.
void Skyobjects::Free(void) {
    for (int i = 0; i < 3; i++) {
        if (sSkyObjBss[i]) {
            FREEQB8(sSkyObjBss[i]);
            sSkyObjBss[i] = NULL;
        }
    }
    for (u32 n = gSkyobjectsCount, i = 0; n != 0; n--, i++) {
        if (skyobjects_borg8[i]) skyobjects_borg8[i] = NULL;
    }
    FREE(skyobjects_borg8, 303);
    gMoonBorg8 = NULL;
}

// Draw the sun, the moon and the stars (outdoor skies only).
Gfx* Skyobjects::Render(Gfx* g) {
    Camera_struct* cam = &gCamera;
    // (written this way to match the original: two returns; the extra use of g ranks it above i)
    if (cam == NULL) return g;
    if (gGlobals.sky.Type != SkyTypeOutdoor) return g;
    UpdateSunMoon();
    // the camera's direction: flat (without height), and its height part
    vec3f flat;
    STACK_PAD(flat);
    vec3f dir;
    STACK_PAD(dir);
    flat.y = 0.0f;
    flat.x = cam->rotation.x;
    flat.z = cam->rotation.z;
    dir.x = cam->rotation.x;
    dir.y = cam->rotation.y;
    dir.z = cam->rotation.z;
    Vec3Normalize(&flat);
    float flatZ = flat.z;
    float flatX = flat.x;
    float flatLength = _sqrtf(SQ(dir.x) + SQ(dir.z));
    float dirY = dir.y;
    RSPFUNC6(g);
    for (int i = 0; i < gSkyobjectsCount; i++) {
        // written this way to match the original: y starts at 0 (GCC then reads the first 0.0f
        // from y's register, which puts y, the facing test and the degree constant in the ROM's $f24-$f28)
        float y = 0.0f;
        // no stars while the sun is up
        if (gSunObjP->pos.x > 0.0f && gSunObjP->pos.x < 180.0f && skyobjectStructs[i].index == SkyObj_Star)
            continue;
        // the direction (the moon wobbles a bit as it goes round)
        float turn = skyobjectStructs[i].pos.y;
        if (skyobjectStructs[i].pos.x > 90.0f && skyobjectStructs[i].pos.x < 270.0f) {
            turn += 180.0f;
            if (skyobjectStructs[i].index == SkyObj_Moon)
                turn -= __sinf(skyobjectStructs[i].pos.x * DTOR_F) * 40.0f;
        }
        else if (skyobjectStructs[i].index == SkyObj_Moon)
            turn += __sinf(skyobjectStructs[i].pos.x * DTOR_F) * 40.0f;
        turn *= DTOR_F;
        // written this way to match the original: one cosine/sine pair for both angles (a variable
        // set twice keeps GCC's scheduler from moving each result copy down to the next call)
        float cosine = __cosf(turn);
        float sine = __sinf(turn);
        float x = (cosine * flatX - sine * flatZ) * 300.0f + (SCREEN_WIDTH / 2);
        float inFront = cosine * flatZ + sine * flatX;
        // the height
        float rise = -(__sinf(skyobjectStructs[i].pos.x * DTOR_F) * 90.0f) * DTOR_F;
        cosine = __cosf(rise);
        sine = __sinf(rise);
        float above = cosine * flatLength - sine * dirY;
        y = (cosine * dirY + sine * flatLength) * 300.0f + (SCREEN_HEIGHT / 2);
        float scale = skyobjectStructs[i].scale;
        // the fog fades them (the moon and the stars faster)
        float fade;
        switch (skyobjectStructs[i].index) {
            case SkyObj_Sun:
                fade = skyobjectStructs[i].col.A * gGlobals.gameVars.weather.fogTime;
                break;
            case SkyObj_Star:
                fade = skyobjectStructs[i].col.A * gGlobals.gameVars.weather.fogTime * 2.0;
                break;
            case SkyObj_Moon:
            default:
                fade = skyobjectStructs[i].col.A * gGlobals.gameVars.weather.fogTime * 1.5;
                break;
        }
        float most = skyobjectStructs[i].col.A;
        if (fade > most) fade = most;
        else if (fade < 0.0f) fade = 0.0f;
        u16 alpha = skyobjectStructs[i].col.A - (u16)fade;
        // the stars fade in as the sun goes down
        if (skyobjectStructs[i].index == SkyObj_Star) alpha = (u8)(alpha * __sinf(-gSunObjP->pos.x * DTOR_F));
        if (inFront > 0.0f && above > 0.0f) {
            u8 red = skyobjectStructs[i].col.R;
            u8 green = skyobjectStructs[i].col.G;
            u8 blue = skyobjectStructs[i].col.B;
            if (skyobjectStructs[i].index == SkyObj_Sun) {
                // the lens flare starts from the sun's middle; the sun has the sky's sun colour
                Borg8Header* sun = skyobjects_borg8[i];
                // written this way to match the original: the picture's size is read before either store
                u16 width = sun->dat.Width;
                u16 height = sun->dat.Height;
                gLensFlarePos.x = x + (width >> 1) * scale;
                gLensFlarePos.y = y + (height >> 1) * scale;
                red = gSunColor.R;
                green = gSunColor.G;
                blue = gSunColor.B;
            }
            // the stars twinkle
            if (skyobjectStructs[i].index == SkyObj_Star) red = green = blue = rand_range(160, 255);
            if (gGlobals.brightness < 1.0f) {
                red = red * gGlobals.brightness;
                green = green * gGlobals.brightness;
                blue = blue * gGlobals.brightness;
                alpha = alpha * gGlobals.brightness;
            }
            g = Borg8_DrawSimple(g, skyobjects_borg8[i], x, y, scale, scale, red, green, blue, alpha);
        }
    }
    return g;
}

// Move the sun and the moon with the clock.
void Skyobjects::UpdateSunMoon(void) {
    for (int i = 0; i < gSkyobjectsCount; i++) {
        switch (skyobjectStructs[i].index) {
            case SkyObj_Sun:
                UpdateSun();
                break;
            case SkyObj_Moon:
                UpdateMoon();
                break;
            case SkyObj_Star:
                break;
        }
    }
}

// Move the sun with the time of day, and work out its direction for the lighting.
void Skyobjects::UpdateSun(void) {
    gSunObjP->pos.x = World::get_timeofDay_float(TerrainPointer) * 360.0f - 90.0f;
    while (gSunObjP->pos.x > 360.0f) gSunObjP->pos.x -= 360.0f;
    // turn (0, 0, 1) by the sun's two angles
    gGlobals.SunPos.x = 0.0f;
    gGlobals.SunPos.y = 0.0f;
    gGlobals.SunPos.z = 1.0f;
    float x = gGlobals.SunPos.x;
    float y = gGlobals.SunPos.y;
    float z = gGlobals.SunPos.z;
    float sinY = __sinf(gSunObjP->pos.y * DTOR_F);
    float cosY = __cosf(gSunObjP->pos.y * DTOR_F);
    float sinX = __sinf(-gSunObjP->pos.x * DTOR_F);
    float cosX = __cosf(-gSunObjP->pos.x * DTOR_F);
    gGlobals.SunPos.y = y * cosX - z * sinX;
    float z1 = y * sinX + z * cosX;
    gGlobals.SunPos.x = x * cosY + z1 * sinY;
    gGlobals.SunPos.z = z1 * cosY - x * sinY;
}

// Move the moon (twice as fast as the sun), work out its direction, and change
// its picture when the phase changes.
void Skyobjects::UpdateMoon(void) {
    Calendar cal;
    STACK_PAD(cal);

    gMoonObjP->pos.x = (World::get_timeofDay_float(TerrainPointer) * 360.0f + 90.0f) * 2;
    while (gMoonObjP->pos.x > 360.0f) gMoonObjP->pos.x -= 360.0f;
    // turn (0, 0, 1) by the moon's two angles
    float x = 0.0f;
    float y = 0.0f;
    float z = 1.0f;
    gGlobals.MoonPos.x = x;
    gGlobals.MoonPos.y = y;
    gGlobals.MoonPos.z = z;
    float sinY = __sinf(gMoonObjP->pos.y * DTOR_F);
    float cosY = __cosf(gMoonObjP->pos.y * DTOR_F);
    float sinX = __sinf(-gMoonObjP->pos.x * DTOR_F);
    float cosX = __cosf(-gMoonObjP->pos.x * DTOR_F);
    gGlobals.MoonPos.y = y * cosX - z * sinX;
    float z1 = y * sinX + z * cosX;
    gGlobals.MoonPos.x = x * cosY + z1 * sinY;
    gGlobals.MoonPos.z = z1 * cosY - x * sinY;
    if (moon_phase == TerrainPointer->moonPhases) return;
    // a new phase: change the picture
    FREEQB8(sSkyObjBss[1]);
    moon_phase = TerrainPointer->moonPhases;
    World::GetCalendarDate(TerrainPointer, &cal);
    u8 waning = (cal.week & 3) >> 1;
    switch (moon_phase) {
        case 0:
            sSkyObjBss[1] = loadBorg8(BORG8_MoonNew);
            break;
        case 1:
            if (waning) sSkyObjBss[1] = loadBorg8(BORG8_MoonWanCrest);
            else sSkyObjBss[1] = loadBorg8(BORG8_MoonWaxCrest);
            break;
        case 2:
            if (waning) sSkyObjBss[1] = loadBorg8(BORG8_MoonQuarter3);
            else sSkyObjBss[1] = loadBorg8(BORG8_MoonQuarter1);
            break;
        case 3:
            sSkyObjBss[1] = loadBorg8(BORG8_MoonFull);
            break;
    }
    gMoonBorg8 = sSkyObjBss[1];
    skyobjects_borg8[gSkyObjectMoonIndex] = sSkyObjBss[1];
}
