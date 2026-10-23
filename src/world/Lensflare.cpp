// =============================================================================
// World: the sun's lens flare
//
// When the sun is on screen outdoors, a row of glowing rings and discs is drawn
// along the line from the sun through the middle of the screen, like light
// reflecting inside a camera lens. The flare fades in and out (10 steps of
// brightness per frame, up to 50), gets smaller and weaker the closer the sun
// is to the middle, and follows the sky's main colour (dimmer at night). When
// the sun is near the middle, it also sets gGlobals.sky.lensFlareVal, which
// brightens the whole screen a little (glare).
//
// Used by: the sky code (Init/Free when a map with a sky loads, Render every
// frame after the sky objects).
//
// ROM: 0x27950-0x27EC0 (Rev 1)
// Data: gLensFlareData, gLensFlarePos, gLensflare (.data) and lensflare_bss
//   (.bss) belong to this file, but build_rom.sh can't place .data/.bss yet;
//   their definitions wait in src/pending_globals/skyObjects.cpp.
// =============================================================================
// BUILD: lensflare 27950   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "world/skyObjects.h"
#include "globals.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "engine/mathN64.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"

#define FLARE_COUNT 8        // pieces of the flare (gLensFlareData)
#define FLARE_FULL 50        // full brightness of the fade (lensflare_bss)
#define FLARE_STEP 10        // brightness change per frame
#define FLARE_EDGE 10.0f     // the sun must be this far inside the screen
#define FLARE_RADIUS 80.0f   // closer to the middle than this: the flare shrinks

// Load the flare's images.
void Lensflare::Init(void) {
    gLensflare = (Borg8Header**)HALLOC(sizeof(Borg8Header*) * FLARE_COUNT, 87);
    gGlobals.lensFlareBool = false;
    for (s32 i = 0; i < FLARE_COUNT; i++) {
        switch (gLensFlareData[i].imgIndex) {
        case 0:
            gLensflare[i] = loadBorg8(Borg8_LensflareFilled);
            break;
        case 1:
            gLensflare[i] = loadBorg8(Borg8_LensflareRing);
            break;
        case 2:
            gLensflare[i] = loadBorg8(Borg8_LensflareFilled);
            break;
        }
    }
    lensflare_bss = 0;
    gLensFlarePos.x = -1.0f;
    gLensFlarePos.y = -1.0f;
}

// Free the flare's images.
void Lensflare::Free(void) {
    for (s32 i = 0; i < FLARE_COUNT; i++) {
        FREEQB8(gLensflare[i]);
        gLensflare[i] = NULL;
    }
    HFREE(gLensflare, 124);
}

// Fade the flare in or out and draw it.
Gfx* Lensflare::Render(Gfx* g) {
    Camera_struct* camera = &gGlobals.gameVars.camera;
    gGlobals.sky.lensFlareVal = 0.0f;
    if (camera == NULL) return g;
    if (gGlobals.sky.Type != SkyTypeOutdoor) return g;

    // Is the sun (gLensFlarePos, in screen pixels) well inside the screen?
    bool visible;
    if (!gGlobals.lensFlareBool || gLensFlarePos.x <= FLARE_EDGE || gLensFlarePos.x >= SCREEN_WIDTH - FLARE_EDGE || gLensFlarePos.y <= FLARE_EDGE || gLensFlarePos.y >= SCREEN_HEIGHT - FLARE_EDGE)
        visible = false;
    else
        visible = true;
    if (visible) {
        if (lensflare_bss < FLARE_FULL) {
            if (FLARE_FULL - lensflare_bss < FLARE_STEP) lensflare_bss = FLARE_FULL;
            else lensflare_bss += FLARE_STEP;
        }
    } else {
        if (lensflare_bss == 0) return g;
        if (lensflare_bss > FLARE_STEP) lensflare_bss -= FLARE_STEP;
        else lensflare_bss = 0;
    }
    if (lensflare_bss == 0) return g;

    // (The padding copies the game's compiler, which gives every local struct its
    // own 64-byte stack slot; GCC 2.95.2 packs them.)
    vec2f centre;
    char slotPadding1[64 - sizeof(vec2f)];
    vec2f offset;      // from the middle of the screen to the sun
    char slotPadding2[64 - sizeof(vec2f)];
    vec2f direction;
    char slotPadding3[64 - sizeof(vec2f)];
    centre.x = SCREEN_WIDTH / 2;
    centre.y = SCREEN_HEIGHT / 2;
    offset.x = gLensFlarePos.x - centre.x;
    offset.y = gLensFlarePos.y - centre.y;
    direction.x = offset.x;
    direction.y = offset.y;
    Vec2Normalize(&direction);
    // 1 in full daylight, less when the sky is darker
    float daylight = 1.0 - (255.0 - (float)gMainColor.R) / 255.0;
    float alpha = lensflare_bss * daylight;
    float distance = Vec2Length(&offset);
    if (distance <= FLARE_RADIUS)
        gGlobals.sky.lensFlareVal =
            daylight * (1.0 - distance / FLARE_RADIUS) * 0.5 * lensflare_bss / FLARE_FULL;

    RSPFUNC6(g);
    for (s32 i = 0; i < FLARE_COUNT; i++) {
        float closeness = distance / FLARE_RADIUS;   // 0 in the middle, 1 at FLARE_RADIUS or more
        if (closeness > 1.0) closeness = 1.0f;
        float size = gLensFlareData[i].f1 * closeness;
        // f0: where on the line through the middle this piece sits
        float x = centre.x + gLensFlareData[i].f0 * offset.x - (gLensflare[i]->dat.Width >> 1) * size;
        float y = centre.y + gLensFlareData[i].f0 * offset.y - (gLensflare[i]->dat.Height >> 1) * size;
        if (size > 0.2) {
            g = Borg8_DrawSimple(g, gLensflare[i], x, y, size, size, gLensFlareData[i].col.R,
                                 gLensFlareData[i].col.G, gLensFlareData[i].col.B, alpha);
        }
    }
    return g;
}
