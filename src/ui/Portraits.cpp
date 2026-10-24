// =============================================================================
// UI: the party portraits
//
// The four party members' faces at the bottom of the screen, each in a
// glowing frame. The row slides up into view (to y 186) or down out of the
// screen (to y 240), 4 pixels per frame.
//
// Used by: the game screen (gameplay HUD).
//
// ROM: 0x26170-0x267D0 (Rev 1; splat name portraits, split off memorymaker)
// =============================================================================
// BUILD: portraits 26170   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "globals.h"
#include "ui/portraits.h"
#include "gameclasses/party.h"

u16 Portraits::screen_bottom;   // PORT: the static member needs a definition on PC (set to SCREEN_HEIGHT when constructed)

#define ROW_UP 186   // screen_bottom when the row is shown (SCREEN_HEIGHT: hidden)
#define WHITE_GLOW {255, 255, 255, 128}

// The game's compiler gave every local array or struct a 64-byte stack slot.
// GCC 2.95.2 doesn't, so each one is followed by padding up to 64 bytes.
// PORT: a matching aid (reserved the rest of the 64-byte stack slot the game's compiler gave a
// local); a no-op on PC, like STACK_PAD. (With 8-byte pointers the size went negative.)
#define SLOT_PAD(var)

// Load the frame image.
void Portraits::InitBorder() { gGlobals.portraitBorder = loadBorg8(BORG8_PortraitHighlight); }

// Has the row arrived? up false: is it fully hidden? up true: fully shown?
u8 Portraits::CheckPos(bool up) {
    u8 arrived = true;
    switch (up) {
    case true:
        arrived = screen_bottom < ROW_UP;
        break;
    case false:
        if (screen_bottom < SCREEN_HEIGHT) arrived = false;
        break;
    }
    return arrived;
}

// Draw the row (sliding it up or down) with white frames.
Gfx *Portraits::Draw(Gfx *g, int up) {
    Color32 frameColors[4] = {WHITE_GLOW, WHITE_GLOW, WHITE_GLOW, WHITE_GLOW};
    SLOT_PAD(frameColors);
    return DrawParty(g, up, frameColors);
}

// colB = colA times <fade> (each channel).
void Portraits::BlendColors(Color32 *colA, Color32 *colB, float fade) {
    colB->R = colA->R * fade;
    colB->G = colA->G * fade;
    colB->B = colA->B * fade;
    colB->A = colA->A * fade;
}

// Slide the row one step, then draw the 4 frames (colors[0..3]) and the faces.
Gfx *Portraits::DrawParty(Gfx *g, int up, Color32 *colors) {
    Color32 col;
    SLOT_PAD(col);
    switch (up) {
    case true:
        if (screen_bottom >= ROW_UP) screen_bottom -= 4;
        break;
    case false:
        if (screen_bottom < SCREEN_HEIGHT) screen_bottom += 4;
        break;
    }
    RSPFUNC6(g);

    BlendColors(&colors[0], &col, gGlobals.brightness);
    g = Borg8_DrawSimple(g, gGlobals.portraitBorder, 84.0f, screen_bottom, 0.8f, 0.8f,
                         col.R, col.G, col.B, col.A);
    BlendColors(&colors[1], &col, gGlobals.brightness);
    g = Borg8_DrawSimple(g, gGlobals.portraitBorder, 122.0f, screen_bottom, 0.8f, 0.8f,
                         col.R, col.G, col.B, col.A);
    BlendColors(&colors[2], &col, gGlobals.brightness);
    g = Borg8_DrawSimple(g, gGlobals.portraitBorder, 160.0f, screen_bottom, 0.8f, 0.8f,
                         col.R, col.G, col.B, col.A);
    BlendColors(&colors[3], &col, gGlobals.brightness);
    g = Borg8_DrawSimple(g, gGlobals.portraitBorder, 198.0f, screen_bottom, 0.8f, 0.8f,
                         col.R, col.G, col.B, col.A);

    // the faces: white (B stays from the last frame color), half see-through
    col.G = 255;
    col.R = 255;
    col.A = 128;
    BlendColors(&col, &col, gGlobals.brightness);
    CharSheet *member0 = PARTY->Members[0];
    if (member0 && member0->portrait)
        g = Borg8_DrawSimple(g, member0->portrait, 90.0f, screen_bottom + 6, 0.75f, 0.75f,
                             col.R, col.G, col.B, col.A);
    CharSheet *member1 = PARTY->Members[1];
    if (member1 && member1->portrait)
        g = Borg8_DrawSimple(g, member1->portrait, 128.0f, screen_bottom + 6, 0.75f, 0.75f,
                             col.R, col.G, col.B, col.A);
    CharSheet *member2 = PARTY->Members[2];
    if (member2 && member2->portrait)
        g = Borg8_DrawSimple(g, member2->portrait, 166.0f, screen_bottom + 6, 0.75f, 0.75f,
                             col.R, col.G, col.B, col.A);
    CharSheet *member3 = PARTY->Members[3];
    if (member3 && member3->portrait)
        g = Borg8_DrawSimple(g, member3->portrait, 204.0f, screen_bottom + 6, 0.75f, 0.75f,
                             col.R, col.G, col.B, col.A);
    return g;
}

// Free the frame image.
void Portraits::FreeBorder() {
    FREEQB8(gGlobals.portraitBorder);
    gGlobals.portraitBorder = NULL;
}
