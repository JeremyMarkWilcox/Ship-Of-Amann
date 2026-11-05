// =============================================================================
// UI: the sundial (the clock in the bottom-left corner of the screen)
//
// A compass ring with a cross whose colour follows the time of day, the moon
// in its current phase, and a sun that circles the ring once a day (a big
// sun by day, a small one at night, fading into each other at dawn and dusk).
//
// Used by: the game screen (gameplay HUD).
//
// ROM: 0x252F0-0x26170 (Rev 1; splat name memorymaker)
// BUILD: memorymaker 252f0
// =============================================================================

#include "globals.h"
#include "ui/sundial.h"
#include "world/world.h"
#include "engine/mathN64.h"

#define FILENAME "./src/sundial.cpp"

// Load the sundial's images.
void Sundial::Init() {
    ALLOC(gSundail, 108);
    gSundail->Ring = loadBorg8(BORG8_CompassRing);
    gSundail->Cross = loadBorg8(BORG8_SundailCross);
    gSundail->MoonPhase0 = loadBorg8(BORG8_SundailMoon0);
    gSundail->MoonPhase1 = loadBorg8(BORG8_SundailMoon1);
    gSundail->MoonPhase2 = loadBorg8(BORG8_SundailMoon2);
    gSundail->MoonPhase3 = loadBorg8(BORG8_SundailMoon3);
    gSundail->MoonPhase4 = loadBorg8(BORG8_SundailMoon4);
    gSundail->MoonPhase5 = loadBorg8(BORG8_SundailMoon5);
    gSundail->SunBig = loadBorg8(BORG8_SundailSunBig);
    gSundail->SunSmall = loadBorg8(BORG8_SundailSunSmall);
    gSundail->moon = 0;
    gSundail->sun = 0;
}

// Draw the sundial.
Gfx *Sundial::Draw(Gfx *g) {
    RSPFUNC6(g);

    // the ring
    u8 red = gGlobals.brightness * 255.0f;
    u8 green = gGlobals.brightness * 255.0f;
    u8 blue = gGlobals.brightness * 255.0f;
    u8 alpha = gGlobals.brightness * 80.0f;
    g = Borg8_DrawSimple(g, gSundail->Ring, 19.0f, 169.0f, 1.0f, 1.0f, red, green, blue, alpha);

    // the moon, in the phase of the current week
    if (gSundail->sun == 0) {
        red = gGlobals.brightness * 160.0f;
        green = gGlobals.brightness * 160.0f;
        blue = gGlobals.brightness * 220.0f;
        alpha = gGlobals.brightness * 160.0f;
        Calendar date;
        STACK_PAD(date);
        World::GetCalendarDate(TerrainPointer, &date);
        u32 secondHalf = (date.week & 3) >> 1;
        Borg8Header *moon = NULL;
        switch (TerrainPointer->moonPhases) {
        case 0:
            moon = gSundail->MoonPhase0;
            break;
        case 1:
            if (secondHalf == 0) moon = gSundail->MoonPhase1;
            else moon = gSundail->MoonPhase2;
            break;
        case 2:
            if (secondHalf == 0) moon = gSundail->MoonPhase3;
            else moon = gSundail->MoonPhase4;
            break;
        case 3:
            moon = gSundail->MoonPhase5;
            break;
        }
        g = Borg8_DrawSimple(g, moon, 39.0f, 189.0f, 1.0f, 1.0f, red, green, blue, alpha);
    }

    // the time of day: minutes (0-719, a day is 720), hours, angle of the sun
    float minutes = (s32)(World::get_timeofDay_float(TerrainPointer) * 720.0f) % 720;
    float hour = minutes / 30.0f;
    minutes *= 0.017453292f;   // pi / 180 (more exact than mathN64.h's dtor)
    float smallSunAlpha = 0.0f;
    float sunX = __sinf(minutes);
    float sunY = __cosf(minutes);
    float bigSunAlpha = smallSunAlpha;
    if (7.0f < hour && hour < 21.0f) { // day
        red = gGlobals.brightness * 255.0f;
        green = gGlobals.brightness * 190.0f;
        blue = gGlobals.brightness * 150.0f;
        bigSunAlpha = 160.0f;
        smallSunAlpha = 0.0f;
    }
    else if (23.0f < hour || hour < 5.0f) { // night
        red = gGlobals.brightness * 120.0f;
        green = gGlobals.brightness * 100.0f;
        blue = gGlobals.brightness * 190.0f;
        bigSunAlpha = 0.0f;
        smallSunAlpha = 160.0f;
    }
    else if (5.0f <= hour && hour <= 7.0f) { // dawn
        red = (hour - 5.0f) * 67.5f + 120.0f;
        green = (hour - 5.0f) * 45.0f + 100.0f;
        blue = 190.0f - (hour - 5.0f) * 20.0f;
        bigSunAlpha = (hour - 5.0f) * 80.0f;
        smallSunAlpha = 160.0f - bigSunAlpha;
    }
    else if (21.0f <= hour && hour <= 23.0f) { // dusk
        red = 255.0f - (hour - 21.0f) * 67.5f;
        green = 190.0f - (hour - 21.0f) * 45.0f;
        blue = (hour - 21.0f) * 20.0f + 150.0f;
        bigSunAlpha = 160.0f - (hour - 21.0f) * 80.0f;
        smallSunAlpha = (hour - 21.0f) * 80.0f;
    }

    // the cross, in the colour of the time of day
    alpha = gGlobals.brightness * 80.0f;
    g = Borg8_DrawSimple(g, gSundail->Cross, 24.0f, 174.0f, 1.0f, 1.0f, red, green, blue, alpha);

    // the sun on the ring
    if (gSundail->moon == 0) {
        // the sun's corner on screen (written this way to match the original:
        // x and y in new locals, not back into sunX/sunY)
        float x = (sunX * 25.0f + 49.0f) - 10.0f;
        float y = (199.0f - sunY * 25.0f) - 10.0f;
        alpha = bigSunAlpha * gGlobals.brightness;
        if (alpha)
            g = Borg8_DrawSimple(g, gSundail->SunBig, x, y, 1.0f, 1.0f, red, green, blue, alpha);
        alpha = smallSunAlpha * gGlobals.brightness;
        if (alpha)
            g = Borg8_DrawSimple(g, gSundail->SunSmall, x, y, 1.0f, 1.0f, red, green, blue, alpha);
    }
    return g;
}

// Hide (1) or show (0) the moon.
void Sundial::ToggleSun(u8 hide) { if (gSundail) gSundail->sun = hide ^ 1; }   // PORT (U25, SP-03): no sundial in a battle (freed with the map HUD): Detect Sun Phase wrote through NULL

// Hide (1) or show (0) the sun.
void Sundial::ToggleMoon(u8 hide) { if (gSundail) gSundail->moon = hide ^ 1; }   // PORT (U25, SP-03): the same for Detect Moon Phase

// Free the images and the sundial.
void Sundial::Free() {
    FREEQB8(gSundail->Ring);
    gSundail->Ring = NULL;
    FREEQB8(gSundail->Cross);
    gSundail->Cross = NULL;
    FREEQB8(gSundail->MoonPhase0);
    gSundail->MoonPhase0 = NULL;
    FREEQB8(gSundail->MoonPhase1);
    gSundail->MoonPhase1 = NULL;
    FREEQB8(gSundail->MoonPhase2);
    gSundail->MoonPhase2 = NULL;
    FREEQB8(gSundail->MoonPhase3);
    gSundail->MoonPhase3 = NULL;
    FREEQB8(gSundail->MoonPhase4);
    gSundail->MoonPhase4 = NULL;
    FREEQB8(gSundail->MoonPhase5);
    gSundail->MoonPhase5 = NULL;
    FREEQB8(gSundail->SunBig);
    gSundail->SunBig = NULL;
    FREEQB8(gSundail->SunSmall);
    gSundail->SunSmall = NULL;
    FREEQBP(gSundail);
    gSundail = NULL;
}
