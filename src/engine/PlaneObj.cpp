// =============================================================================
// Engine: plane objects (flat textured squares in the 3D world)
//
// A PlaneObj is a square of four vertices with an optional Borg1 texture,
// placed with a position, a rotation and a size. The game draws shadows and
// the floating damage numbers in combat with them.
//
// Used by: player shadows (PlayerData), combat stat indicators.
//
// ROM: 0x4CE80-0x4D9B0 (Rev 1; splat name unk_4ce80, up to the light code)
// BUILD: unk_4ce80 4ce80
// =============================================================================

#include "globals.h"
#include "engine/PlaneObj.h"
#include "engine/particle.h"

// F3DEX2 form of gSP1Triangle: libreultra's 2.0I gbi.h only has the F3DEX one (vertex
// indices in the second word); the game's microcode is F3DEX2 (indices in the first word).
// TODO(builder): move this into scripts/patch_gbi.py with the other F3DEX2 macros.
#undef gSP1Triangle
#define gSP1Triangle(pkt, v0, v1, v2, flag)                                        \
    {                                                                              \
        Gfx *_g = (Gfx *)(pkt);                                                    \
        _g->words.w0 = _SHIFTL(G_TRI1, 24, 8) | __gsSP1Triangle_w1f(v0, v1, v2, flag); \
        _g->words.w1 = 0;                                                          \
    }

#define CosPIOver4 0.707107  // cos(45 degrees): the square's corners

// The render settings shared by all plane objects (in the data block).
extern Gfx gPlaneObjDlist[];

// Start drawing plane objects. flags 1: test the depth buffer; 4: another
// render mode.
Gfx *PlaneObj_SetupGfx(Gfx *g, u32 flags) {
    gSPDisplayList(g++, gPlaneObjDlist);
    if (flags & 1) {
        gSPSetGeometryMode(g++, 0x200000 | G_SHADE | G_ZBUFFER);
        gDPSetDepthSource(g++, G_ZS_PIXEL);
    }
    else {
        gSPSetGeometryMode(g++, 0x200000 | G_SHADE);
        gDPSetDepthSource(g++, G_ZS_PRIM);
    }
    if (flags & 4) {
        gDPSetRenderMode(g++, 0x552230, 0);
    }
    else {
        gDPSetRenderMode(g++, 0x504A50, 0);
    }
    return g;
}

// Load the plane's texture (if it has one).
Gfx *PlaneObj_GetTexture(Gfx *g, PlaneObj *plane) {
    Borg2Struct settings;
    STACK_PAD(settings);
    settings.flags = B2S_ClampY;
    if (plane->borg1p)
        g = loadTextureImage(PrepareTexture(g, plane->borg1p, Graphics::GetBufferChoice()), plane->borg1p, &settings);
    return g;
}

// Draw the plane at <pos>, turned by <rot>, <scale> big.
Gfx *PlaneObj_Render(Gfx *g, PlaneObj *plane, vec3f *pos, vec3f *rot, vec2f *scale) {
    u8 fb = Graphics::GetBufferChoice();
    Vec3Copy(pos, &plane->pos);
    Vec3Copy(rot, &plane->rot);
    Vec2Copy(scale, &plane->scale);
    vec2f size;  // the square's half width and height
    STACK_PAD(size);
    size.x = scale->x * 25.0f;
    size.y = scale->y * 25.0f;
    guTranslate(&plane->transMtx[fb], pos->x * 16.0f, pos->y * 16.0f, pos->z * 16.0f);
    guAlign(&plane->alignMtx[fb], 0.0, rot->x + NORMALIZE_MIN, rot->y, rot->z);
    guScale(&plane->ScaleMtx[fb], 0.04f, 0.04f, 0.04f);
    // the texture's corners (in 1/64 texels); written this way to match the original:
    // all four set in both branches, even the ones that are always 0
    s16 left, right, top, bottom;
    if (plane->borg1p) {
        left = 0;
        bottom = 0;
        right = (plane->borg1p->dat->Width << 6) * plane->UScale;
        top = plane->borg1p->dat->Height << 6;
    }
    else {
        // no texture: plain shaded colours
        left = 0;
        right = 0;
        bottom = 0;
        top = 0;
        gDPPipeSync(g++);
        gDPSetCombine(g++, 0xFFFFFF, 0xFFFE793C);
        gSPTexture(g++, 0, 0, 0, 0, 0);
    }
    // (each corner's colour is worked out before its position, as in the ROM's
    // constants)
    u8 red, green, blue, alpha;
    red = plane->vertCols[0].R * gGlobals.brightness;
    green = plane->vertCols[0].G * gGlobals.brightness;
    blue = plane->vertCols[0].B * gGlobals.brightness;
    alpha = plane->vertCols[0].A * gGlobals.brightness;
    SetVtx(&plane->verts[fb][0].v, size.x * -CosPIOver4, size.y * CosPIOver4, 0.0, 0, left, top, red, green, blue, alpha);
    red = plane->vertCols[1].R * gGlobals.brightness;
    green = plane->vertCols[1].G * gGlobals.brightness;
    blue = plane->vertCols[1].B * gGlobals.brightness;
    alpha = plane->vertCols[1].A * gGlobals.brightness;
    SetVtx(&plane->verts[fb][1].v, size.x * CosPIOver4, size.y * CosPIOver4, 0.0, 0, right, top, red, green, blue, alpha);
    red = plane->vertCols[3].R * gGlobals.brightness;
    green = plane->vertCols[3].G * gGlobals.brightness;
    blue = plane->vertCols[3].B * gGlobals.brightness;
    alpha = plane->vertCols[3].A * gGlobals.brightness;
    SetVtx(&plane->verts[fb][2].v, size.x * -CosPIOver4, size.y * -CosPIOver4, 0.0, 0, left, bottom, red, green, blue, alpha);
    red = plane->vertCols[2].R * gGlobals.brightness;
    green = plane->vertCols[2].G * gGlobals.brightness;
    blue = plane->vertCols[2].B * gGlobals.brightness;
    alpha = plane->vertCols[2].A * gGlobals.brightness;
    SetVtx(&plane->verts[fb][3].v, size.x * CosPIOver4, size.y * -CosPIOver4, 0.0, 0, right, bottom, red, green, blue, alpha);
    gSPMatrix(g++, &plane->transMtx[fb], G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH);
    gSPMatrix(g++, &plane->alignMtx[fb], G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
    gSPMatrix(g++, &plane->ScaleMtx[fb], G_MTX_MODELVIEW | G_MTX_MUL | G_MTX_NOPUSH);
    gSPVertex(g++, &plane->verts[fb], 4, 0);
    gSP1Triangle(g++, 0, 1, 2, 0);
    gSP1Triangle(g++, 2, 1, 3, 0);
    return g;
}

// Set up, load the texture and draw, all in one.
Gfx *PlaneObj_FastRender(Gfx *g, PlaneObj *plane, vec3f *pos, vec3f *rot, vec2f *scale, u32 flags) {
    return PlaneObj_Render(PlaneObj_GetTexture(PlaneObj_SetupGfx(g, flags), plane), plane, pos, rot, scale);
}
