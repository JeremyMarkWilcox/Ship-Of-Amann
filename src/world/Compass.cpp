// =============================================================================
// World: the compass in the corner of the screen
//
// The compass is a ring picture with four letters (N, S, E, W) that move
// around it as the camera turns. A letter in front of the camera fades out
// and the one behind it shows clearly. Everything gets darker with the
// screen brightness (gGlobals.brightness).
//
// Used by: the zone engine (it draws the compass while walking around).
//
// ROM: 0x24B60-0x252F0 (Rev 1); yaml name "compass"
// Data: gCompass belongs to this file; its definition waits in
//   src/pending_globals/compass.cpp.
// BUILD: compass 24b60
// =============================================================================

#include "globals.h"
#include "world/compass.h"
#include "engine/heapN64.h"
#include "borg/freeQueue.h"
#include "engine/mathN64.h"
#include "engine/graphics.h"
#include "borg/borg8.h"
#include "borg/Borgindecies.h"

#define FILENAME "./src/compass.cpp"

// The middle of the compass on the screen (the ring's corner is at 241, 169)
#define COMPASS_X 271.0f
#define COMPASS_Y 199.0f
#define LETTER_SIZE 8.0f   // half a letter picture

// Allocate the compass and load its pictures.
void Compass::Init(void) {
    ALLOC(gCompass, 101);
    gCompass->ring = loadBorg8(BORG8_CompassRing);
    gCompass->N = loadBorg8(BORG8_CompassNorth);
    gCompass->S = loadBorg8(BORG8_CompassSouth);
    gCompass->E = loadBorg8(BORG8_CompassEast);
    gCompass->W = loadBorg8(BORG8_CompassWest);
}

// Draw the compass, turned to match the camera's direction `dir` (x and z).
// NOTE (V2, 2026-11-03): the names of the east and west pictures are the wrong way round: BORG8_CompassEast (gCompass->E)
// shows "W" and is drawn where west is (+x is east, as on the world map); the screen is right, the names aren't.
Gfx* Compass::Draw(Gfx* g, vec2f* dir) {
    vec2f axis;
    STACK_PAD(axis);
    u8 red, green, blue, alpha;
    float x, y;

    RSPFUNC6(g);
    // the ring: white, see-through
    red = gGlobals.brightness * 255.0f;
    green = gGlobals.brightness * 255.0f;
    blue = gGlobals.brightness * 255.0f;
    alpha = gGlobals.brightness * 80.0f;
    g = Borg8_DrawSimple(g, gCompass->ring, 241.0f, 169.0f, 1.0f, 1.0f, red, green, blue, alpha);
    // how much the camera looks along x and along z
    axis.x = 1.0f;
    axis.y = 0.0f;
    float alongX = Vec2Dot(dir, &axis);
    axis.x = 0.0f;
    axis.y = 1.0f;
    float alongZ = Vec2Dot(dir, &axis);
    // the letters' offsets from the middle (25), and their fading (95)
    float xOffset = alongX * 25.0f;
    float xFade = alongX * 95.0f;
    float zOffset = alongZ * 25.0f;
    float zFade = alongZ * 95.0f;
    // the letters: light blue
    red = gGlobals.brightness * 160.0f;
    green = gGlobals.brightness * 160.0f;
    blue = gGlobals.brightness * 220.0f;
    // each letter: its place on the ring, then how clearly it shows
    x = (COMPASS_X - xOffset) - LETTER_SIZE;
    y = (zOffset + COMPASS_Y) - LETTER_SIZE;
    alpha = (160.0f - zFade) * gGlobals.brightness;
    g = Borg8_DrawSimple(g, gCompass->N, x, y, 1.0f, 1.0f, red, green, blue, alpha);
    x = (xOffset + COMPASS_X) - LETTER_SIZE;
    y = (COMPASS_Y - zOffset) - LETTER_SIZE;
    alpha = (zFade + 160.0f) * gGlobals.brightness;
    g = Borg8_DrawSimple(g, gCompass->S, x, y, 1.0f, 1.0f, red, green, blue, alpha);
    x = (zOffset + COMPASS_X) - LETTER_SIZE;
    y = (xOffset + COMPASS_Y) - LETTER_SIZE;
    alpha = (160.0f - xFade) * gGlobals.brightness;
    g = Borg8_DrawSimple(g, gCompass->E, x, y, 1.0f, 1.0f, red, green, blue, alpha);
    x = (COMPASS_X - zOffset) - LETTER_SIZE;
    y = (COMPASS_Y - xOffset) - LETTER_SIZE;
    alpha = (xFade + 160.0f) * gGlobals.brightness;
    g = Borg8_DrawSimple(g, gCompass->W, x, y, 1.0f, 1.0f, red, green, blue, alpha);
    return g;
}

// Free the compass pictures and the compass itself.
void Compass::Free(void) {
    FREEQB8(gCompass->ring);
    FREEQB8(gCompass->N);
    FREEQB8(gCompass->S);
    FREEQB8(gCompass->E);
    FREEQB8(gCompass->W);
    FREE(gCompass, 209);
}
