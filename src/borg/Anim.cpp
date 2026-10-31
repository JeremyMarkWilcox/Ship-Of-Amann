// =============================================================================
// Borg asset system: drawing and animating models ("borganim")
//
// The code that turns loaded Borg files into pictures on screen:
//   - Borg 1 textures: loading them into the RDP's texture memory, and
//     scrolling ("moving") textures
//   - Borg 5 models: transform matrices of every part of a model
//   - Borg 6 animations and Borg 7 animated objects (with branches between
//     animations, and particles)
//   - the scene: drawing a model with its lights, colours and render modes
// (The original file name was ./src/borganim.cpp.)
//
// Used by: almost everything that draws a 3D model (actors, the world,
// combat, menus with 3D models, the title screen).
//
// ROM: 0x94320-0x994D0 (Rev 1)
//
// All 76 functions match.
// =============================================================================
// BUILD: n64Borg/anim 94320

#include "port/port_log.h"   // PORT (P1)
#include "globals.h"
#include "port/tex_cache.h"   // PORT: moving textures change their pixels in place (A5 G5)
#include "include_rom.h"
#include "borg/n64Borg.h"
#include "port/picture.h"   // PORT (stage H): the wide picture's aspect

#define FILENAME "./src/borganim.cpp"

// This file's own variables. They are defined in this file in the original;
// until the build can place our data they are only declared here.
void* gAnimUnusedPointer;   // set by SetAnimUnusedPointer (unused)  // PORT: was extern (N64 data block). zero in the ROM too (0xE5370)
Borg1Header* gLastTexture;   // the texture loaded last  // PORT: was extern (N64 data block). zero in the ROM too (0xE5374)
vec3f gLookAtLastSide;   // last good side vector of some_matrix_func  // PORT: was extern (N64 data block). initial values from ROM 0xE5444, filled at start-up (port/data_image.h)
MtxF_t gBoneScratchMtx;   // scratch matrix for ComputePartMatrices  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
MtxF_t some_mtx;   // a scene's root matrix (ComputeSceneMatrices)  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
MtxF_t unused_matrix;   // root matrix for ComputeSceneMatricesFrom  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
u32 gBorg7TickStarted;   // set on the first Borg7_TickOnce (never read)  // PORT: was extern (N64 data block). zero in the ROM too (0xE5450)
u32 gBorg7TickAnimStarted;   // set on the first Borg7_TickAnimation (never read)  // PORT: was extern (N64 data block). no Rev 1 address known; zero assumed (bss), check in A3
Random gBorg7Rand;   // random branches in Borg7_TickOnce  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
Random gAniRandSeed;   // random branches in Borg7_TickAnimation  // PORT: was extern (N64 data block). no Rev 1 address known; zero assumed (bss), check in A3
vec3f sZeroVec;   // (0,0,0), used by Borg7_Render  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too
vec3f gLightCameraPos;   // camera position for lighting  // PORT: was extern (N64 data block). initial values from ROM 0xE5438, filled at start-up (port/data_image.h)
Gfx gDefaultRenderModeDL[20];   // default render state display list  // PORT: was extern (N64 data block). initial values from ROM 0xE5398, filled at start-up (port/data_image.h) (size from the N64 layout)
Light gWhiteLight;   // white ambient light  // PORT: was extern (N64 data block). initial values from ROM 0xE5378, filled at start-up (port/data_image.h) (no Rev 1 address known yet)
Light gBlackLight;   // black ambient light  // PORT: was extern (N64 data block). zero in the ROM too (0xE5388) (no Rev 1 address known yet)
Gfx sEndDL = gsSPEndDisplayList();  // a lone gsSPEndDisplayList (marks empty lists)  // PORT: was extern (N64 data block); its value is known

// Forget the texture loaded last.
void ForgetLastTexture() {
    gLastTexture = NULL;
}

// Set an unknown pointer (unused).
void SetAnimUnusedPointer(void* p) {
    gAnimUnusedPointer = p;
}

// Bytes per pixel of a Borg 1 texture type (-1: 4 bits per pixel).
s8 GetN64ImageDimension(s16 type) {
    s8 depth;
    switch (type) {
        case B1_RGBA32:
            depth = 4;
            break;
        case B1_RGBA16:
        case B1_IA16:
            depth = 2;
            break;
        case B1_CI4:
        case B1_IA4:
        case B1_I4:
            depth = -1;
            break;
        default:
            CRASH("GetN64ImageDimension", "unknown image type");
            // (falls through)
        case B1_CI8:
        case B1_IA8:
        case B1_I8:
            depth = 1;
            break;
    }
    return depth;
}

// Size in bytes of a bitmap w pixels wide and h high, with `depth` bytes per
// pixel (-1: 4 bits). At least 8 bytes per row.
int GetBitmapSize(int w, int h, s32 depth) {
    if (depth == -1) {
        if (w / 2 < 8) return h << 3;
        return (w * h) / 2;
    }
    if (w * depth >= 8) return w * h * depth;
    return h << 3;
}

// Half of x, rounded down to an even number (except 1). Used for the sizes
// of the smaller mipmap levels.
u32 half(int x) {
    u32 ret = x >> 1;
    if (ret != 1 && (ret & 1)) ret--;
    return ret;
}

// log2 of x: how often it can be halved until it reaches 0, minus one.
int getPow2(u32 x) {
    int pow = -1;
    while (x != 0) {
        pow++;
        x = half(x);
    }
    return pow;
}

// log2 of x / y.
s32 Log2Ratio(s32 x, s32 y) {
    return getPow2(x / y);
}

// Load a texture for drawing, scrolling it first if it is a moving texture.
Gfx* PrepareTexture(Gfx* g, Borg1Header* b1, u8 bufferchoice) {
    if (b1->dat->flag & B1_Moving) {
        if ((b1->dat->move & 0xF) == 0 && (b1->dat->move & 0xF0)) {
            // move every frame, by the high nibble
            if (b1->dat->type < B1_CI8) moveBitmap16(b1, b1->dat->move >> 4);
            else moveBitmap32(b1, b1->dat->move >> 4);
            SwapMovingTexture(b1);
            goto load;
        }
        // the low nibble counts frames up to the high nibble
        u8 move = b1->dat->move;
        u32 speed = move >> 4;
        if (speed == (move & 0xF)) {
            if (b1->dat->type < B1_CI8) moveBitmap16(b1, speed);
            else moveBitmap32(b1, speed);
            SwapMovingTexture(b1);
            b1->dat->move &= 0xF;
        } else {
            b1->dat->move += 0x10;
        }
    }
load:
    if (b1->dat->dList) {
        // the texture comes with its own display list
        gSPDisplayList(g++, osVirtualToPhysical(b1->dat->dList));
    } else {
        g = borganim_LoadTextureImage(g, b1);
    }
    gLastTexture = b1;
    return g;
}

// Scroll a 32-bit texture sideways by `amount` pixels. The texture has two
// bitmaps: the one shown now is read, the other one is written (then
// SwapMovingTexture swaps them). On the N64 odd rows were stored with their words
// swapped in pairs (the RDP's texture memory layout), hence a "^ 2" there; on PC
// the rows are plain (PORT: see port/borg/convert_b1.cpp).
void moveBitmap32(Borg1Header* b1, int amount) {
    u32* src;
    u32* dst;
    if (b1->dat->bmp == b1->bitmapA) {
        src = (u32*)b1->bitmapA;
        dst = (u32*)b1->bitmapB;
    } else {
        src = (u32*)b1->bitmapB;
        dst = (u32*)b1->bitmapA;
    }
    u8 h = b1->dat->Height;
    int w = b1->dat->Width;
    s16 x;
    for (s16 y = 0; y < h; y++) {
        int row = y * w;
        u16 mask = w;
        if (y & 1) {
            for (x = 0; x < w; x++) {
                // PORT: plain rows on PC (the N64 had odd rows TMEM-swapped: "^ 2" on both indices). The
                // texture converter un-swaps them (port/borg/convert_b1.cpp), as Fast3D reads plain rows.
                s16 from = x + w - amount & ~mask;
                dst[row + x] = src[row + from];
            }
        } else {
            for (x = 0; x < w; x++) {
                s16 from = x + w - amount & ~mask;
                // written this way to match the original, last resort: empty asm, no code;
                // one more use of `from` so the source index is worked out before x steps
                dst[row + x] = src[row + from];
            }
        }
    }
    Port_TexMemChanged(dst, (size_t)w * h * sizeof(u32));   // PORT: Fast3D cached the old pixels here (port/tex_cache.h)
}

// Scroll a 16-bit texture sideways by `amount` pixels (see moveBitmap32).
void moveBitmap16(Borg1Header* b1, int amount) {
    u16* src;
    u16* dst;
    if (b1->dat->bmp == b1->bitmapA) {
        src = (u16*)b1->bitmapA;
        dst = (u16*)b1->bitmapB;
    } else {
        src = (u16*)b1->bitmapB;
        dst = (u16*)b1->bitmapA;
    }
    u8 h = b1->dat->Height;
    int w = b1->dat->Width;
    s16 x;
    for (s16 y = 0; y < h; y++) {
        int row = y * w;
        u16 mask = w;
        if (y & 1) {
            for (x = 0; x < w; x++) {
                // PORT: plain rows on PC (the N64 had odd rows TMEM-swapped: "^ 2" on both indices). The
                // texture converter un-swaps them (port/borg/convert_b1.cpp), as Fast3D reads plain rows.
                s16 from = x + w - amount & ~mask;
                dst[row + x] = src[row + from];
            }
        } else {
            for (x = 0; x < w; x++) {
                s16 from = x + w - amount & ~mask;
                // written this way to match the original, last resort: empty asm, no code;
                // one more use of `from` so the source index is worked out before x steps
                dst[row + x] = src[row + from];
            }
        }
    }
    Port_TexMemChanged(dst, (size_t)w * h * sizeof(u16));   // PORT: Fast3D cached the old pixels here (port/tex_cache.h)
}

// Swap a moving texture's two bitmaps (show the one just written).
void SwapMovingTexture(Borg1Header* b1) {
    if (b1->dat->bmp == b1->bitmapA) {
        b1->dat->bmp = b1->bitmapB;
    } else {
        b1->dat->bmp = (u8*)b1->bitmapA;
    }
}

// RSP segment addresses: segment 0xB holds the bitmap, 0xC the palette.
// PORT: with bit 0 set: Fast3D treats an address as segmented only then (Interpreter::SegAddr), as the converted
// display lists do (A3). Unmarked, Fast3D would read 0x0B000000 as a pointer (found by the walker, A5 G1).
#define SEGMENT_ADDR(seg, offset) ((((seg) << 24) + (offset)) | 1)

// Load `words` 16-bit words of bitmap into TMEM with one LoadBlock. (The
// original repeats this whole sequence in every case of the switch below.)
#define LOAD_BITMAP_16(words)                                                                \
    gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, bitmap);                         \
    gDPSetTile(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);  \
    gDPLoadSync(g++);                                                                        \
    gDPLoadBlock(g++, G_TX_LOADTILE, 0, 0, (words) - 1, 0);                                  \
    gDPPipeSync(g++)

// Load a whole texture (all its mipmap levels) into the RDP's texture memory
// with one LoadBlock; colour-indexed textures also load their palette.
// (Each case is written out in full and ends with `break`: written this way to match.)
Gfx* borganim_LoadTextureImage(Gfx* g, Borg1Header* b1) {
    gDPPipeSync(g++);
    gDPTileSync(g++);
    gSPSegment(g++, 0xB, osVirtualToPhysical(b1->dat->bmp));
    gSPSegment(g++, 0xC, osVirtualToPhysical(b1->dat->pallette));

    // total size of all mipmap levels
    s32 total = 0;
    // where the RSP finds the bitmap and the palette (segments 0xB and 0xC)
    u32 bitmap = SEGMENT_ADDR(0xB, 0);
    u32 palette = SEGMENT_ADDR(0xC, 0);
    s8 depth = GetN64ImageDimension((s16)b1->dat->type);
    u32 w = b1->dat->Width;
    u32 h = b1->dat->Height;
    for (s32 i = 0; i <= (s8)b1->dat->lods; i++) {
        total += GetBitmapSize(w, h, depth);
        w = half(w);
        h = half(h);
    }

    // the bitmap is loaded as 16-bit words (32-bit for RGBA32)
    s32 words;
    switch ((s16)b1->dat->type) {
        case B1_RGBA32:
            words = total >> 2;
            gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 1, bitmap);
            gDPSetTile(g++, G_IM_FMT_RGBA, G_IM_SIZ_32b, 0, 0, G_TX_LOADTILE, 0, 0, 0, 0, 0, 0, 0);
            gDPLoadSync(g++);
            gDPLoadBlock(g++, G_TX_LOADTILE, 0, 0, words - 1, 0);
            gDPPipeSync(g++);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        case B1_RGBA16:
            words = total >> 1;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        case B1_IA16:
            words = total >> 1;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        case B1_CI8:
            words = total >> 1;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_RGBA16);
            gDPLoadTLUT_pal256(g++, palette);
            break;
        case B1_IA8:
            words = total >> 1;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        case B1_I8:
            words = total >> 1;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        case B1_CI4:
            words = (total << 1) >> 2;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_RGBA16);
            gDPLoadTLUT_pal16(g++, 0, palette);
            break;
        case B1_IA4:
        case B1_I4:
            words = (total << 1) >> 2;
            LOAD_BITMAP_16(words);
            gDPSetTextureLUT(g++, G_TT_NONE);
            break;
        default:
            CRASH("borganim.cpp:LoadTextureImage", "TEXTURE TYPE NOT SUPPORTED");
    }
    return g;
}

// The tile's line width: x rounded up to a multiple of `unit` texels (at least
// one unit), in 64-bit TMEM words. `pad` is how much was added.
#define TILE_LINE(x, unit, shift, pad)                                  \
    if ((x) < (unit)) pad = (unit) - (x);                               \
    else if ((x) & ((unit) - 1)) pad = (unit) - ((x) & ((unit) - 1));   \
    else pad = 0;                                                       \
    line = ((x) + pad) >> (shift)

// Set up the RDP tiles for every mipmap level of a texture that was loaded
// with borganim_LoadTextureImage, using the material's wrap/mirror/filter flags.
Gfx* loadTextureImage(Gfx* g, Borg1Header* b1, Borg2Struct* material) {
    s8 lods;
    u32 cmt;
    u32 width;
    u32 height;
    u32 lrt;
    s16 flags;
    if (material) flags = material->flags;
    else flags = 0;

    gDPPipeSync(g++);
    gDPTileSync(g++);
    if (b1->dat->flag & B1_TDDetail) {
        gDPSetTextureDetail(g++, G_TD_DETAIL);
    } else if (b1->dat->flag & B1_TDSharpen) {
        gDPSetTextureDetail(g++, G_TD_SHARPEN);
    } else {
        gDPSetTextureDetail(g++, G_TD_CLAMP);
    }
    if ((s8)b1->dat->lods > 0) {
        gDPSetTextureLOD(g++, G_TL_LOD);
    } else {
        gDPSetTextureLOD(g++, G_TL_TILE);
    }

    // wrap, clamp or mirror in each direction
    cmt = G_TX_CLAMP;
    u32 cms = ((flags & B2S_ClampY) == 0) << 1;
    if (flags & B2S_XMirror) cms |= G_TX_MIRROR;
    if (flags & B2S_YNoMirror) cmt = G_TX_NOMIRROR;
    if (flags & B2S_YMirror) cmt |= G_TX_MIRROR;

    width = b1->dat->Width;
    height = b1->dat->Height;
    lods = b1->dat->lods;
    int x = width;          // size of this mipmap level
    lrt = height;
    u32 tmem = 0;           // where this level goes in TMEM
    for (s32 i = 0; i <= lods; i++) {
        u32 masks = getPow2(x);
        u32 maskt = getPow2(lrt);
        u32 shifts = Log2Ratio(width, x);
        u32 shiftt = Log2Ratio(height, lrt);
        int pad;
        u32 line;
        switch ((s16)b1->dat->type) {
            case B1_RGBA32:
                TILE_LINE(x, 2, 2, pad);
                gDPSetTile(g++, G_IM_FMT_RGBA, G_IM_SIZ_32b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_RGBA16:
                TILE_LINE(x, 4, 2, pad);
                gDPSetTile(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_IA16:
                TILE_LINE(x, 4, 2, pad);
                gDPSetTile(g++, G_IM_FMT_IA, G_IM_SIZ_16b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_CI8:
                TILE_LINE(x, 8, 3, pad);
                gDPSetTile(g++, G_IM_FMT_CI, G_IM_SIZ_8b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_IA8:
                TILE_LINE(x, 8, 3, pad);
                gDPSetTile(g++, G_IM_FMT_IA, G_IM_SIZ_8b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_I8:
                TILE_LINE(x, 8, 3, pad);
                gDPSetTile(g++, G_IM_FMT_I, G_IM_SIZ_8b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_CI4:
                TILE_LINE(x, 16, 4, pad);
                gDPSetTile(g++, G_IM_FMT_CI, G_IM_SIZ_4b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_IA4:
                TILE_LINE(x, 16, 4, pad);
                gDPSetTile(g++, G_IM_FMT_IA, G_IM_SIZ_4b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            case B1_I4:
                TILE_LINE(x, 16, 4, pad);
                gDPSetTile(g++, G_IM_FMT_I, G_IM_SIZ_4b, line, tmem, i, 0, cmt, maskt, shiftt, cms, masks, shifts);
                break;
            default:
                line = 0;  // (the original sets it before the crash call)
                CRASH("borganim.cpp:LoadTextureImage", "TEXTURE TYPE NOT SUPPORTED");
        }
        gDPSetTileSize(g++, i, 0, 0, (x - 1) << G_TEXTURE_IMAGE_FRAC, (lrt - 1) << G_TEXTURE_IMAGE_FRAC);
        tmem += line * lrt;
        x = half(x);
        lrt = half(lrt);
    }
    return g;
}

// What SceneData::segmentData points to (only the unused function below reads it).
struct SceneSegmentData {
    u32 unk0;
    s32 listCount;      // 0x04: display lists to draw
    u8 unk8[0x24];
    Gfx** lists;        // 0x2C
    u32 unk30;
    void* segments[2];  // 0x34: segment 0xA data, one per frame
    s32 perFrame;       // 0x3C: use segments[frame] (else segments[0])
};
#define SEGMENT_DATA(scene) ((SceneSegmentData*)(scene)->segmentData)

// Draw a scene's extra display lists, with their segment 0xA data (unused).
Gfx* DrawSceneExtraLists(Gfx* g, SceneData* scene, int frame) {
    if (SEGMENT_DATA(scene)->perFrame) {
        gSPSegment(g++, 0xA, osVirtualToPhysical(SEGMENT_DATA(scene)->segments[frame]));
    } else {
        gSPSegment(g++, 0xA, osVirtualToPhysical(SEGMENT_DATA(scene)->segments[0]));
    }
    Gfx** lists = SEGMENT_DATA(scene)->lists;
    for (int n = SEGMENT_DATA(scene)->listCount; n != 0; n--, lists++) {
        gSPDisplayList(g++, osVirtualToPhysical(*lists));
    }
    return g;
}

#define DtoR_f 0.017453292f  // degrees to radians

// Model part transform, type 0: rotate (Y, then X, then Z), scale, move.
// (The matrix values are worked out column by column, and the angles are read
// before they are turned into radians: both orders match the ROM.)
void Borg5Transform_op0(Borg5Transform* t, MtxF_t* mf) {
    float ax = t->rot.x;
    float ay = t->rot.y;
    float az = t->rot.z;
    // Degrees to radians.
    ax *= DtoR_f;
    ay *= DtoR_f;
    az *= DtoR_f;
    float sinY = __sinf(ay);
    float cosY = __cosf(ay);
    float sinX = __sinf(ax);
    float cosX = __cosf(ax);
    float sinZ = __sinf(az);
    float cosZ = __cosf(az);
    float m00 = (cosX * cosZ + sinX * sinY * sinZ) * t->scale.x;
    float m10 = (-cosX * sinZ + sinX * sinY * cosZ) * t->scale.y;
    float m20 = sinX * cosY * t->scale.z;
    float m01 = cosY * sinZ * t->scale.x;
    float m11 = cosY * cosZ * t->scale.y;
    float m21 = -sinY * t->scale.z;
    float m02 = (-sinX * cosZ + cosX * sinY * sinZ) * t->scale.x;
    float m12 = (sinX * sinZ + cosX * sinY * cosZ) * t->scale.y;
    float m22 = cosX * cosY * t->scale.z;
    (*mf)[0][0] = m00;
    (*mf)[1][0] = m10;
    (*mf)[2][0] = m20;
    (*mf)[0][1] = m01;
    (*mf)[1][1] = m11;
    (*mf)[2][1] = m21;
    (*mf)[0][2] = m02;
    (*mf)[1][2] = m12;
    (*mf)[2][2] = m22;
    (*mf)[3][0] = t->pos.x;
    (*mf)[3][1] = t->pos.y;
    (*mf)[3][2] = t->pos.z;
    (*mf)[0][3] = 1.0f;
    (*mf)[1][3] = 1.0f;
    (*mf)[2][3] = 1.0f;
    (*mf)[3][3] = 1.0f;
}

// Model part transform, type 1: rotate and scale around a pivot point, then move.
// (Same order rules as type 0: angles read first, products column by column.)
void Borg5Transform_op1(Borg5Transform* t, MtxF_t* mf) {
    vec3f offset;   // where the pivot point ends up after rotating and scaling
    STACK_PAD(offset);
    vec3f pivot;    // a copy of t->pivot
    STACK_PAD(pivot);
    float ax = t->rot.x;
    float ay = t->rot.y;
    float az = t->rot.z;
    // Degrees to radians.
    ax *= DtoR_f;
    ay *= DtoR_f;
    az *= DtoR_f;
    float sinY = __sinf(ay);
    float cosY = __cosf(ay);
    float sinX = __sinf(ax);
    float cosX = __cosf(ax);
    float sinZ = __sinf(az);
    float cosZ = __cosf(az);
    float m00 = cosZ * cosX * t->scale.x;
    float m10 = (-sinZ * cosY + cosZ * sinX * sinY) * t->scale.y;
    float m20 = (sinZ * sinY + cosZ * sinX * cosY) * t->scale.z;
    float m01 = sinZ * cosX * t->scale.x;
    float m11 = (cosZ * cosY + sinZ * sinX * sinY) * t->scale.y;
    float m21 = (-cosZ * sinY + sinZ * sinX * cosY) * t->scale.z;
    float m02 = -sinX * t->scale.x;
    float m12 = cosX * sinY * t->scale.y;
    float m22 = cosX * cosY * t->scale.z;
    (*mf)[0][0] = m00;
    (*mf)[1][0] = m10;
    (*mf)[2][0] = m20;
    (*mf)[0][1] = m01;
    (*mf)[1][1] = m11;
    (*mf)[2][1] = m21;
    (*mf)[0][2] = m02;
    (*mf)[1][2] = m12;
    (*mf)[2][2] = m22;
    pivot.x = t->pivot.x;
    pivot.y = t->pivot.y;
    pivot.z = t->pivot.z;
    offset.x = m00 * pivot.x + m10 * pivot.y + m20 * pivot.z;
    offset.y = m01 * pivot.x + m11 * pivot.y + m21 * pivot.z;
    offset.z = m02 * pivot.x + m12 * pivot.y + m22 * pivot.z;
    (*mf)[3][0] = t->pos.x - offset.x;
    (*mf)[3][1] = t->pos.y - offset.y;
    (*mf)[3][2] = t->pos.z - offset.z;
    (*mf)[0][3] = 1.0f;
    (*mf)[1][3] = 1.0f;
    (*mf)[2][3] = 1.0f;
    (*mf)[3][3] = 1.0f;
}

// Model part transform, type 2: rotation by minus the angles; the scale is
// stored in the fourth column (used later by ApplyScaleColumn).
// (The rotation part is filled column by column: that order matches the ROM.)
void Borg5Transform_op2(Borg5Transform* t, MtxF_t* mf) {
    float sinx = __sinf(-t->rot.x * DtoR_f);
    float cosx = __cosf(-t->rot.x * DtoR_f);
    float siny = __sinf(-t->rot.y * DtoR_f);
    float cosy = __cosf(-t->rot.y * DtoR_f);
    float sinz = __sinf(-t->rot.z * DtoR_f);
    float cosz = __cosf(-t->rot.z * DtoR_f);
    (*mf)[0][0] = cosz * cosx;
    (*mf)[1][0] = sinz * cosy + cosz * sinx * siny;
    (*mf)[2][0] = sinz * siny - cosz * sinx * cosy;
    (*mf)[0][1] = -sinz * cosx;
    (*mf)[1][1] = cosz * cosy - sinz * sinx * siny;
    (*mf)[2][1] = cosz * siny + sinz * sinx * cosy;
    (*mf)[0][2] = sinx;
    (*mf)[1][2] = -cosx * siny;
    (*mf)[2][2] = cosx * cosy;
    (*mf)[3][0] = t->pos.x;
    (*mf)[3][1] = t->pos.y;
    (*mf)[3][2] = t->pos.z;
    (*mf)[0][3] = t->scale.x;
    (*mf)[1][3] = t->scale.y;
    (*mf)[2][3] = t->scale.z;
    (*mf)[3][3] = 1.0f;
}

// Build a "look at" matrix: placed at pos, facing away from target, with
// `up` as the up direction (the last good side vector is kept when up is
// parallel to the view direction).
void some_matrix_func(MtxF_t* mf, float posX, float posY, float posZ, float targetX, float targetY,
                      float targetZ, float upX, float upY, float upZ) {
    vec3f dir;
    STACK_PAD(dir);
    vec3f side;
    STACK_PAD(side);
    vec3f up;
    STACK_PAD(up);
    dir.x = posX - targetX;
    dir.y = posY - targetY;
    dir.z = posZ - targetZ;
    guNormalize(&dir.x, &dir.y, &dir.z);
    side.x = upY * dir.z - upZ * dir.y;
    side.y = upZ * dir.x - upX * dir.z;
    side.z = upX * dir.y - upY * dir.x;
    float len = _sqrtf(SQ(side.x) + SQ(side.y) + SQ(side.z));
    // (the ROM's constant is one bit above 1e-6: the original compiler rounded 0.000001 up)
    if (len < 1.0000000000000002e-6) {
        // up is parallel to the view direction: keep the last good side vector
        side = gLookAtLastSide;
    } else {
        len = 1.0 / len;
        side.x *= len;
        side.y *= len;
        side.z *= len;
        gLookAtLastSide = side;
    }
    Vec3Cross(&up, &dir, &side);
    (*mf)[3][0] = posX;
    (*mf)[3][1] = posY;
    (*mf)[3][2] = posZ;
    (*mf)[0][3] = 0.0;
    (*mf)[1][3] = 0.0;
    (*mf)[2][3] = 0.0;
    (*mf)[0][0] = side.x;
    (*mf)[0][1] = side.y;
    (*mf)[0][2] = side.z;
    (*mf)[1][0] = up.x;
    (*mf)[1][1] = up.y;
    (*mf)[1][2] = up.z;
    (*mf)[2][0] = dir.x;
    (*mf)[2][1] = dir.y;
    (*mf)[2][2] = dir.z;
    (*mf)[3][3] = 1.0f;
}

// Model part transform, type 3: only a direction (the Z axis turned by the
// rotation's yaw and pitch) in the third row.
void Borg5Transform_op3(Borg5Transform* t, MtxF_t* mf) {
    vec3f out;
    STACK_PAD(out);
    vec3f angles;
    STACK_PAD(angles);
    vec3f in;
    STACK_PAD(in);
    MtxF_t rot;
    // guRotateRPYF takes the first two angles the other way round
    angles.y = t->rot.x;
    angles.x = t->rot.y;
    angles.z = t->rot.z;
    in.x = 0.0;
    in.y = 0.0;
    in.z = 1.0f;
    guRotateRPYF(rot, angles.x, angles.y, 0.0);
    MtxXFMF(&out, &rot, &in);
    (*mf)[0][3] = 1.0f;
    (*mf)[1][3] = 1.0f;
    (*mf)[2][3] = 1.0f;
    (*mf)[3][3] = 1.0f;
    (*mf)[0][0] = 0.0;
    (*mf)[0][1] = 0.0;
    (*mf)[0][2] = 0.0;
    (*mf)[1][0] = 0.0;
    (*mf)[1][1] = 0.0;
    (*mf)[1][2] = 0.0;
    (*mf)[3][0] = 0.0;
    (*mf)[3][1] = 0.0;
    (*mf)[3][2] = 0.0;
    (*mf)[2][0] = out.x;
    (*mf)[2][1] = out.y;
    (*mf)[2][2] = out.z;
}

// Model part transform, type 4: a "look at" matrix from the rotation
// (yaw/pitch give the direction, roll turns the up vector).
void Borg5Transform_op4(Borg5Transform* t, MtxF_t* mf) {
    vec3f pos;
    STACK_PAD(pos);
    vec3f aim;
    STACK_PAD(aim);
    vec3f angles;
    STACK_PAD(angles);
    vec3f up;
    STACK_PAD(up);
    vec3f in;
    STACK_PAD(in);
    vec3f out;
    STACK_PAD(out);
    MtxF_t rot;
    pos.x = t->pos.x;
    pos.y = t->pos.y;
    pos.z = t->pos.z;
    // guRotateRPYF takes the first two angles the other way round
    angles.y = t->rot.x;
    angles.x = t->rot.y;
    angles.z = t->rot.z;
    in.x = 0.0;
    in.y = 0.0;
    in.z = 1.0f;
    guRotateRPYF(rot, angles.x, angles.y, 0.0);
    MtxXFMF(&out, &rot, &in);
    aim.x = pos.x - out.x;
    aim.y = pos.y - out.y;
    aim.z = pos.z - out.z;
    in.x = 0.0;
    in.y = 1.0f;
    in.z = 0.0;
    guRotateRPYF(rot, 0.0, 0.0, angles.z);
    MtxXFMF(&out, &rot, &in);
    up.x = out.x;
    up.y = out.y;
    up.z = out.z;
    some_matrix_func(mf, pos.x, pos.y, pos.z, aim.x, aim.y, aim.z, up.x, up.y, up.z);
}

// Build the matrix of a model part with the transform type it uses.
void Borg5Transform_ops(Borg5Transform* t, MtxF_t* mf) {
    switch (t->mtxOp) {
        case 0:
            Borg5Transform_op0(t, mf);
            break;
        case 1:
            Borg5Transform_op1(t, mf);
            break;
        case 2:
            Borg5Transform_op2(t, mf);
            break;
        case 3:
            Borg5Transform_op3(t, mf);
            break;
        case 4:
            Borg5Transform_op4(t, mf);
    }
}

// Apply the scale kept in the fourth column (see Borg5Transform_op2) to the
// rotation part, and make a normal matrix of it.
void ApplyScaleColumn(MtxF_t* in, MtxF_t* out) {
    // each row: read its three values, scale them by the fourth, write them out
    float scale, x, y, z;
    scale = (*in)[0][3];
    x = (*in)[0][0];
    y = (*in)[0][1];
    z = (*in)[0][2];
    x *= scale;
    y *= scale;
    z *= scale;
    (*out)[0][0] = x;
    (*out)[0][1] = y;
    (*out)[0][2] = z;
    scale = (*in)[1][3];
    x = (*in)[1][0];
    y = (*in)[1][1];
    z = (*in)[1][2];
    x *= scale;
    y *= scale;
    z *= scale;
    (*out)[1][0] = x;
    (*out)[1][1] = y;
    (*out)[1][2] = z;
    scale = (*in)[2][3];
    x = (*in)[2][0];
    y = (*in)[2][1];
    z = (*in)[2][2];
    x *= scale;
    y *= scale;
    z *= scale;
    (*out)[2][0] = x;
    (*out)[2][1] = y;
    (*out)[2][2] = z;
    (*out)[3][0] = (*in)[3][0];
    (*out)[3][1] = (*in)[3][1];
    (*out)[3][2] = (*in)[3][2];
    (*out)[0][3] = 0.0;
    (*out)[1][3] = 0.0;
    (*out)[2][3] = 0.0;
    (*out)[3][3] = 1.0;
}

// Copy a matrix (when it is a different one) and set its scale column to 1.
void CopyMatrixUnscaled(MtxF_t* in, MtxF_t* out) {
    if (out != in) {
        MTXCPY(*out, *in);
    }
    (*out)[0][3] = 1.0f;
    (*out)[1][3] = 1.0f;
    (*out)[2][3] = 1.0f;
}

// Compute the matrices of a model part and (recursively) its linked parts,
// starting from the parent's matrix.
void ComputePartMatrices(Borg5Transform* t, MtxF_t* parent) {
    MtxF_t mf;
    Borg5Transform_ops(t, &gBoneScratchMtx);
    some_matrix_func_1(&mf, parent, &gBoneScratchMtx);
    ApplyScaleColumn(&mf, t->matrices->mfs + 1);
    Borg5Transform** links = t->links;
    u32 count = t->tier;
    t->flag = (t->flag & ~2) | 0x10;
    while (count) {
        ComputePartMatrices(*links, &mf);
        count--;
        links++;
    }
}

// Compute all matrices of a scene (from its own matrix, or the identity).
void ComputeSceneMatrices(SceneData* scene) {
    if (scene->flags & SCENE_0004) {
        MTXCPY(some_mtx, scene->matrixA);
    } else {
        guMtxIdentF(some_mtx);
    }
    ComputeModelMatrices(scene, &some_mtx);
    scene->sceneTicked = true;
}

// Compute all matrices of a scene, starting from `mf` (unused).
void ComputeSceneMatricesFrom(SceneData* scene, MtxF_t* mf) {
    if (scene->flags & SCENE_0004) {
        ofunc_sub_800abd94(&unused_matrix, mf, &scene->matrixA);
    } else {
        MTXCPY(unused_matrix, *mf);
    }
    ComputeModelMatrices(scene, &unused_matrix);
}

// Compute the matrices of every part of a scene's model: the camera (when
// the model has one), the bones, and the parts linked to them.
void ComputeModelMatrices(SceneData* scene, MtxF_t* mf) {
    MtxF_t root, mf1, mf2, mf3, mf5, persp;
    Borg5Data* model = &scene->borg5->dat;
    MTXCPY(root, *mf);
    CopyMatrixUnscaled(&root, &root);
    // (written this way to match the original, last resort: 4 empty asms, no code; gcse counts
    // them, which changes its table size, so the two addresses it keeps across the
    // guPerspectiveF call get the ROM's stack slots)
    Borg5Transform* t = model->transforms;
    int left = model->transformCount;
    Borg5Transform* next;
    int rest;
    if (model->borg3P) {
        // the first transform is the camera
        next = t + 1;
        rest = left - 1;
        if (!(scene->flags & SCENE_0040)) {
            // (written this way to match the original, last resort: empty asm, no code; t and
            // left count as changed here, so next/rest below are worked out again like in the ROM)
            if (scene->flags & SCENE_0008) {
                if (scene->flags & SCENE_0010) {
                    CopyMatrixUnscaled(&scene->matrixB, &mf5);
                } else {
                    Borg5Transform_ops(t, &mf2);
                    CopyMatrixUnscaled(&scene->matrixB, &mf1);
                    some_matrix_func_1(&mf5, &mf2, &mf1);
                }
            } else if (scene->flags & SCENE_0010) {
                Borg5Transform_ops(t, &scene->matrixB);
                CopyMatrixUnscaled(&scene->matrixB, &mf5);
            } else {
                Borg5Transform_ops(t, &mf2);
                some_matrix_func_1(&mf5, &root, &mf2);
            }
            next = t + 1;
            rest = left - 1;
            ApplyScaleColumn(&mf5, t->matrices->mfs + 1);
            MTXCPY(t->matrices->mfs[0], t->matrices->mfs[1]);
            MTXCPY(scene->matrixB, t->matrices->mfs[0]);
            MtxInverseRST(t->matrices->mfs + 1, &scene->matrixC);
            Borg5Struct2* sub = t->matrices;
            sub->mfs[0][3][0] *= 16.0f;
            sub->mfs[0][3][1] *= 16.0f;
            sub->mfs[0][3][2] *= 16.0f;
            MtxInverseRST(sub->mfs, &scene->matrixD);
            // written this way to match the original: the empty do-while (0) makes no code but
            // keeps &scene->matrixD in a register and `model` on the stack, like the ROM
            do {} while (0);
            Borg3Header* b3 = model->borg3P;
            float nearZ = b3->dat.nearplane * 16.0f;
            // written this way to match the original (last resort, outside round 4): empty asms
            // (no code) and a pin of persp to $a0 (the 1st argument register), so the 2.0
            // constant is loaded after persp, the flag and the far plane, like in the ROM.
            // The first asm makes nearZ come first and says $a0 is lost here.
            float (*perspArg)[4] = persp;
            u32 flag = t->flag;
            // the flag read and the $a0 set-up come before the constant's register ($f4)
            t->flag = flag | 2;
            float farZ = b3->dat.farplane * 16.0f;
            // PORT (stage H): the camera's aspect times the port's factor (1: Fast3D widens the field itself; a test
            // switch can set another; port/picture.h)
            guPerspectiveF(perspArg, b3->perspnorm + scene->perspNormIndex, b3->dat.fovy,
                           b3->dat.aspect * Port_PictureAspectFactor(), nearZ, farZ, 2.0);
            MTXCPY(scene->matrixE, persp);
            some_other_matrix_math(&mf3, &persp, &scene->matrixD);
            if (scene->flags & SCENE_4000) {
                guMtxF2L(persp, &b3->dat.mtx_[scene->perspNormIndex]);
            } else {
                guMtxF2L(mf3, &b3->dat.mtx_[scene->perspNormIndex]);
            }
        }
        t = next;
        left = rest;
    }
    // the bones (Borg 4 count includes one extra)
    int i = model->borg4Count - 1;
    if (model->borg4Count != 0 && i != 0) {
        do {
            if (scene->flags & SCENE_0020) {
                Borg5Transform_ops(t, &mf3);
            } else {
                Borg5Transform_ops(t, &mf2);
                some_matrix_func_1(&mf3, &root, &mf2);
            }
            ApplyScaleColumn(&mf3, t->matrices->mfs);
            next = t + 1;
            rest = left - 1;
            MTXCPY(t->matrices->mfs[1], t->matrices->mfs[0]);
            t->flag |= 2;
            i--;
            t = next;
            left = rest;
        } while (i != 0);
    }
    // the rest: only the parts flagged 0x100, with their linked parts
    for (i = left; i != 0; i--, t++) {
        if (t->flag & 0x100) ComputePartMatrices(t, &root);
    }
}

// Convert the computed matrices of a scene to the RSP's fixed-point format (unused).
void ConvertSceneMatrices(SceneData* scene) {
    Borg5Header* b5 = scene->borg5;
    Borg5Transform* t = b5->dat.transforms;
    int count = b5->dat.transformCount;
    u8 buffer = scene->perspNormIndex;
    for (int i = 0; i < count; i++, t++) {
        if (t->flag & 2) guMtxF2L(t->matrices->mfs[0], &t->matrices->mtxs[buffer]);
    }
}

// Move every computed part of a scene by `offset` (unused).
void MoveSceneParts(SceneData* scene, vec3f* offset) {
    Borg5Header* b5 = scene->borg5;
    Borg5Transform* t = b5->dat.transforms;
    int count = b5->dat.transformCount;
    if (count > 0) {
        int i = count;
        do {
            i--;
            if (t->flag & 2) {
                Borg5Struct2* sub = t->matrices;
                MtxF_t* m = &sub->mfs[1];
                (*m)[3][0] += offset->x;
                (*m)[3][1] += offset->y;
                (*m)[3][2] += offset->z;
                m = &sub->mfs[0];
                (*m)[3][0] += offset->x * 16.0f;
                (*m)[3][1] += offset->y * 16.0f;
                (*m)[3][2] += offset->z * 16.0f;
            }
            t++;
        } while (i != 0);
    }
}

// Store how far every part moved since RememberPartPositions (unused).
void StorePartMovement(SceneData* scene) {
    Borg5Header* b5 = scene->borg5;
    Borg5Transform* t = b5->dat.transforms;
    for (s32 i = b5->dat.transformCount; i != 0; i--, t++) {
        Borg5Struct2* sub = t->matrices;
        MtxF_t* m = &sub->mfs[1];
        sub->moved.x = (*m)[3][0] - sub->lastPos.x;
        sub->moved.y = (*m)[3][1] - sub->lastPos.y;
        sub->moved.z = (*m)[3][2] - sub->lastPos.z;
    }
}

// Remember where every part is now (for StorePartMovement; unused).
void RememberPartPositions(SceneData* scene) {
    Borg5Transform* t = scene->borg5->dat.transforms;
    for (s32 i = scene->borg5->dat.transformCount; i != 0; i--, t++) {
        Borg5Struct2* sub = t->matrices;
        MtxF_t* m = &sub->mfs[1];
        sub->moved.x = 0.0;
        sub->moved.y = 0.0;
        sub->moved.z = 0.0;
        sub->lastPos.x = (*m)[3][0];
        sub->lastPos.y = (*m)[3][1];
        sub->lastPos.z = (*m)[3][2];
    }
}

// Connect an animation (Borg 6) to a scene: its targets are stored as file
// numbers or indices; turn them into pointers to the loaded files, model
// parts or data.
void ConnectBorg6ToScene(SceneData* scene, Borg6Header* b6) {
    if (b6 && (b6->flag & 1) == 0) {
        Borg6Struct4* track = b6->struct4;
        s32 count = b6->dat->struct1Count;
        b6->sceneDat = scene;
        for (s32 i = 0; i < count; i++, track++) {
            Borg6Struct1* target = track->struct1;
            // PORT: the file number kept by the converter: borgInd may already hold the pointer a previous header
            // stored (see Borg6Struct1::fileIndex; A4 M5)
            Borg5Header* file = (Borg5Header*)getLoadedBorg(target->fileIndex);
            switch ((s32)target->type) {
                case 0: {
                    // track->target is an offset into another Borg file's data
                    intptr_t data;   // PORT: intptr_t (was int; it ends up a pointer)
                    switch (get_borg_listing_type(target->fileIndex)) {   // PORT: the kept file number, as above
                        case 0:
                            data = (intptr_t)((intptr_t)track->target + sizeof(borgHeader));
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 1:
                            data = (intptr_t)(&((Borg1Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 2:
                            data = (intptr_t)(&((Borg2Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 3:
                            data = (intptr_t)(&((Borg3Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 4:
                            data = (intptr_t)(&((Borg4Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 5:
                            data = (intptr_t)(&((Borg5Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        case 6:
                            data = (intptr_t)(&((Borg6Header*)track->target)->dat);
                            data += (intptr_t)file;
                            track->target = (void*)data;
                            break;
                        default:
                            break;
                    }
                    target->borgInd = (uintptr_t)file;
                    break;
                }
                case 1: {
                    // track->target is the number of a part of the scene's model
                    Borg5Transform* t = scene->borg5->dat.transforms + (int)(intptr_t)track->target;   // PORT: the index kept in the pointer slot
                    track->target = t;
                    target->borgInd = (uintptr_t)t;
                    break;
                }
                case 2: {
                    // track->target is the number of a material of a Borg 2 file: animate its tint
                    Borg2Header* b2 = (Borg2Header*)file;
                    target->borgInd = (uintptr_t)file;
                    track->target = &b2->dat->materials[(int)(intptr_t)track->target].tint;   // PORT: the index kept in the pointer slot
                    break;
                }
                case 3:
                    target->borgInd = (uintptr_t)file;
                    break;
            }
        }
        b6->flag |= 1;
    }
}

// Add an animation to a scene (to the front of its list).
void Scene_SetBorg6(SceneData* scene, Borg6Header* b6) {
    if ((b6->flag & 1) == 0) {
        ConnectBorg6ToScene(scene, b6);
    }
    Borg6Header* first = scene->borg6;
    if (first == NULL) {
        scene->borg6 = b6;
    } else {
        b6->link2 = first;
        scene->borg6->link = b6;
        scene->borg6 = b6;
    }
}

// Take an animation out of its scene's list.
void unlinkBorg6(Borg6Header* b6) {
    if (b6 == NULL) return;
    SceneData* scene = b6->sceneDat;
    if (scene == NULL) return;
    if (b6->link) b6->link->link2 = b6->link2;
    if (b6->link2) b6->link2->link = b6->link;
    if (b6 == scene->borg6) scene->borg6 = b6->link2;
    b6->link2 = NULL;
    b6->link = NULL;
}

// Set the viewport of a model's camera to the rectangle (x0,y0)-(x1,y1) (unused).
void SetModelCameraViewport(Borg5Header* b5, s32 x0, int y0, s32 x1, int y1) {
    Borg3Header* b3 = b5->dat.borg3P;
    if (b3) {
        b3->dat.viewportP->vp.vtrans[0] = (x0 + x1) / 2;
        b3->dat.viewportP->vp.vtrans[1] = (y0 + y1) / 2;
        b3->dat.viewportP->vp.vscale[0] = ((x0 < x1) ? x1 - x0 : x0 - x1) / 2;
        b3->dat.viewportP->vp.vscale[1] = ((y0 < y1) ? y1 - y0 : y0 - y1) / 2;
    }
}

// Give a scene's camera a viewport.
void SetSceneViewport(SceneData* scene, Vp* vp) {
    Borg3Header* b3 = scene->borg5->dat.borg3P;
    if (b3) b3->dat.viewportP = vp;
}

// Load a model (Borg 5 file number `borg_5`) and make a scene for it.
SceneData* BorgAnimLoadScene(u32 borg_5) {
    SceneData* scene;
    ALLOC(scene, 2759);
    CLEAR(scene);
    scene->locatorScene1 = NULL;
    scene->locatorScene2 = NULL;
    setBorgFlag();
    Borg5Header* b5 = (Borg5Header*)getBorgItem(borg_5);
    scene->borg5 = b5;
    if (b5 == NULL) {
        HFREE(scene, 2779);
        CRASH("BorgAnimLoadScene", "GetBorgItem failed");
    }
    scene->sceneTicked = false;
    scene->flags = 0;
    scene->perspNormIndex = 0;
    scene->aniTime = 1;
    scene->aniSpeed = 0;
    scene->borg6 = NULL;
    guMtxIdentF(scene->matrixA);
    guMtxIdentF(scene->matrixB);
    scene->colorFloats.x = 1.0f;
    scene->colorFloats.y = 1.0f;
    scene->colorFloats.z = 1.0f;
    scene->colorFloats.w = 1.0f;
    CLEAR(&scene->DirLights);
    CLEAR(&scene->envLight);
    scene->maxLights = 0;
    scene->currLights = 0;
    // locator i: the first material whose locator number is i (or -1)
    for (u8 i = 0; i < 8; i++) {
        bool found = false;
        int j = 0;
        while (!found && j < scene->borg5->dat.borg2Count) {
            if (scene->borg5->dat.borg2p[j]->dat->locator.A == i) found = true;
            else j++;
        }
        if (found) scene->locators[i] = j;
        else scene->locators[i] = -1;
    }
    scene->scalar.x = 1.0;
    scene->scalar.y = 1.0;
    scene->scalar.z = 1.0;
    sprintf(scene->borg5_char, "%i", borg_5);
    return scene;
}

// Free a scene and its model.
void borganim_free(SceneData* scene) {
    borg5_free(scene->borg5);
    HFREE(scene, 2870);
}

// Load animation file number `index` (Borg 6).
Borg6Header* loadBorg6(int index) {
    clearBorgFlag();
    return (Borg6Header*)getBorgItem(index);
}

// Free an animation.
void passto_borg_6_free(Borg6Header* b6) {
    borg_6_free(b6);
}

// Load animated object number `index` (Borg 7) with a scene for its model,
// and start its particles.
Borg7Header* loadBorg7(u32 index, ParticleHeadStruct* particles) {
    setBorgFlag();
    Borg7Header* b7 = (Borg7Header*)getBorgItem(index);
    if (b7->dat.subCount) {
        b7->sceneDat = BorgAnimLoadScene(b7->sets->b6->dat->borg5);
    }
    b7->sceneDat->particleHead = particles;
    Borg7_StartParticles(b7);
    return b7;
}

// Free an animated object (Borg 7): stop its particles, take its animations
// out of the scene, free the scene and the object.
void Borg7_Free(Borg7Header* b7) {
    if (b7->sceneDat) {
        Particle::UnsetSceneEmmiter(b7->sceneDat->particleHead, b7->sceneDat);
    }
    for (s32 i = 0; i < b7->dat.subCount; i++) {
        if (b7->dat.sub[i].flag & 2) unlinkBorg6(b7->sets[i].b6);
    }
    borganim_free(b7->sceneDat);
    borg7_free(b7);
}

// Start the object's current animation (add it to the scene).
void Borg7_StartAnimation(Borg7Header* b7) {
    if ((b7->current->sub->flag & 2) == 0) {
        Scene_SetBorg6(b7->sceneDat, b7->current->b6);
        b7->current->sub->flag |= 2;
    }
}

// Stop the object's current animation (take it out of the scene).
void Borg7_StopAnimation(Borg7Header* b7) {
    if ((b7->current->sub->flag & 2) != 0) {
        unlinkBorg6(b7->current->b6);
        b7->current->sub->flag &= ~2;
    }
}

// Restart the object's scene animation.
void Borg7_RestartAnimation(Borg7Header* b7) {
    RestartSceneAnimations(b7->sceneDat);
}

// Switch the object to another animation (a branch). The last few
// animations used are kept loaded in a small cache (AnimCache entries).
void takeBranch(Borg7Header* b7, Borg7Struct2* branch) {
    if (AnimCache > 3) CRASH("TakeBranch", "AnimCache out of range");
    Borg7_StopAnimation(b7);
    bool found = false;
    u32 slot = 0;
    b7->current->b6 = NULL;
    struct_1* next = &b7->sets[branch->toSet];
    Borg7Struct1* sub = next->sub;
    Borg7AnimChache* cache = &b7->aniChache;
    b7->current = next;
    u32 index = sub->borg6;
    while (!found && slot < AnimCache) {
        if (cache->indecies[slot] == index) found = true;
        else slot++;
    }
    if (!found) {
        // not cached: drop the oldest, shift the others, load it in front
        s32 memBefore, memAfter;
        if (cache->anis[AnimCache - 1] != NULL) {
            memBefore = get_memUsed();
            borg_6_free(cache->anis[AnimCache - 1]);
            memAfter = get_memUsed();
            cache->anis[AnimCache - 1] = NULL;
            borg_mem[7] -= memAfter - memBefore;
            cache->indecies[AnimCache - 1] = 0;
        }
        for (slot = AnimCache - 1; slot != 0; slot--) {
            cache->anis[slot] = cache->anis[slot - 1];
            cache->indecies[slot] = cache->indecies[slot - 1];
        }
        clearBorgFlag();
        memBefore = get_memUsed();
        cache->anis[0] = (Borg6Header*)getBorgItem(index);
        memAfter = get_memUsed();
        cache->indecies[0] = index;
        borg_mem[7] += memAfter - memBefore;
        b7->current->b6 = cache->anis[0];
    } else {
        b7->current->b6 = cache->anis[slot];
    }
    Borg7_StartAnimation(b7);
    Borg7_RestartAnimation(b7);
}

// Make sure the current animation runs, at normal speed.
void animate_borg7(Borg7Header* b7) {
    if ((b7->current->sub->flag & 2) == 0) Borg7_StartAnimation(b7);
    Scene::SetSpeed(b7->sceneDat, 1);
}

// True when the current animation has played to its end.
bool Borg7_AnimationExpired(Borg7Header* b7) {
    return b7->current->b6->dat->aniLength <= b7->sceneDat->aniTime;
}

// Does nothing.
void Borg7_DoNothing() {
}

// Choose the next animation, if the current animation set has a branch to it.
void Borg7_SetAnimation(Borg7Header* b7, s16 ani) {
    Borg7Struct1* sub = b7->current->sub;
    Borg7Struct2* branch = sub->p;
    s32 i = sub->subSubCount;
    while (true) {
        if (i == 0) return;  // no branch to that animation
        if (ani == branch->ani) break;
        i--;
        branch++;
    }
    b7->currentAni = ani;
}

// Advance an animated object by one tick. Returns true when it switched
// animation (or restarted it).
bool Borg7_TickOnce(Borg7Header* b7) {
    vec3f pos;
    STACK_PAD(pos);
    if (!gBorg7TickStarted) gBorg7TickStarted = true;
    bool branched = false;
    Borg7Struct1* sub = b7->current->sub;
    // written this way to match the original: one branch/rand/i shared by both loops
    Borg7Struct2* branch;
    s32 rand;
    s32 i;
    if (Borg7_AnimationExpired(b7)) {
        // at the end: pick a branch at random (by weight), else loop
        branch = sub->p;
        rand = gBorg7Rand.Range(0, 99);
        bool taken = false;
        for (i = sub->subSubCount; i != 0; i--, branch++) {
            if (b7->currentAni == branch->ani || branch->ani == 0xFF) {
                rand -= branch->weight;
                if (rand < 1) {
                    branched = true;
                    takeBranch(b7, branch);
                    taken = true;
                    break;
                }
            }
        }
        if (!taken) {
            branched = true;
            Borg7_RestartAnimation(b7);
        }
        Borg7_StartParticles(b7);
    } else if (b7->prevAni != b7->currentAni) {
        // a new animation was chosen: branches that may interrupt it (flag 1)
        branch = sub->p;
        rand = gBorg7Rand.Range(0, 99);
        for (i = sub->subSubCount; i != 0; i--, branch++) {
            if (b7->currentAni == branch->ani && (branch->flag & 1)) {
                rand -= branch->weight;
                if (rand < 1) {
                    branched = true;
                    takeBranch(b7, branch);
                    Borg7_StartParticles(b7);
                    break;
                }
            }
        }
    } else {
        animate_borg7(b7);
        Scene::Tick(b7->sceneDat);
    }
    b7->prevAni = b7->currentAni;
    b7->currentAni = b7->nextAni;
    Scene::GetTansformPos(b7->sceneDat, &pos, b7->dat.transformIndex);
    // (noMoveTicks is read as signed here, as in the original)
    if ((s16)b7->noMoveTicks != 0 || branched) {
        b7->moved.x = 0.0;
        b7->moved.y = 0.0;
        b7->moved.z = 0.0;
    } else {
        b7->moved.x = pos.x - b7->lastPos.x;
        b7->moved.y = pos.y - b7->lastPos.y;
        b7->moved.z = pos.z - b7->lastPos.z;
    }
    if (branched) b7->noMoveTicks = 2;
    else if ((s16)b7->noMoveTicks != 0) b7->noMoveTicks--;
    b7->lastPos.x = pos.x;
    b7->lastPos.y = pos.y;
    b7->lastPos.z = pos.z;
    return branched;
}

// Written this way to match the original: the first two i++ are wrapped in do/while (0)
//   loops (one level, then two), which make no code but weigh i's uses more, so i outranks
//   branched and sub like in the ROM. The third i++ stays plain: a loop
//   note there blocks the scheduler, and the ROM moves the Tick argument load above it.
//   What the ROM shows: the first loop is not a "real" loop for the optimizer
//   (the 0xFF constant is never moved out of it), so it is written with labels;
//   both ends of the first loop jump into the second loop's StartParticles call;
//   noMoveTicks is tested as a signed value and read again for the decrement.
//   The flag test's empty else and the speed pinned to $a1 fix two delay slots
//   (outside round twenty's candidate; see the comments there).
// Advance an animated object by `delta` ticks. Returns true when it
// switched animation (or restarted it).
bool Borg7_TickAnimation(Borg7Header* b7, int delta) {
    vec3f pos;
    STACK_PAD(pos);
    if (!gBorg7TickAnimStarted) gBorg7TickAnimStarted = true;
    int i = 0;
    bool branched = false;
    Borg7Struct1* sub = b7->current->sub;
    while (i < delta) {
        Borg7Struct2* branch;
        int rand;
        s32 n;
        if (Borg7_AnimationExpired(b7)) {
            // the animation ended: take a random branch that starts from it
            bool taken;
            branch = sub->p;
            rand = gAniRandSeed.Range(0, 99);
            n = sub->subSubCount;
            taken = false;
            do i++; while (0); // written this way to match the original (see above)
            // walk the n branches (a loop written with labels, see above)
            goto test1;
        next1:
            branch++;
        test1:
            if (n != 0) {
                if (b7->currentAni == (u16)branch->ani || branch->ani == 0xFF) {
                    rand -= (u32)branch->weight;
                    if (rand < 1) {
                        branched = true;
                        takeBranch(b7, branch);
                        taken = true;
                        goto done1;
                    }
                }
                n--;
                goto next1;
            }
        done1:
            if (!taken) {
                // no branch chosen: restart the animation
                branched = true;
                Borg7_RestartAnimation(b7);
            }
            goto start_particles;
        } else if (b7->prevAni != b7->currentAni) {
            // a new animation was asked for: take a branch to it, if one is chosen
            branch = sub->p;
            rand = gAniRandSeed.Range(0, 99);
            n = sub->subSubCount;
            do do i++; while (0); while (0); // written this way to match the original (see above)
            while (true) {
                if (n == 0) break;
                n--;
                if (b7->currentAni == (u16)branch->ani) {
                    if (branch->flag & 1) {
                        rand -= (u32)branch->weight;
                        if (rand < 1) {
                            branched = true;
                            takeBranch(b7, branch);
                        start_particles:
                            Borg7_StartParticles(b7);
                            break;
                        }
                    } else {
                        // written this way to match the original: an empty asm (no code) so the
                        // flag test's branch keeps an empty delay slot instead of taking branch++
                    }
                }
                branch++;
            }
        } else {
            if ((b7->current->sub->flag & 2) == 0) Borg7_StartAnimation(b7);
            // written this way to match the original: the speed is pinned to $a1 (the 2nd
            // argument register) and read by an empty asm, so it is set before the scene load
            int speed = 1;
            Scene::SetSpeed(b7->sceneDat, speed);
            i++;
            Scene::Tick(b7->sceneDat);
        }
        b7->prevAni = b7->currentAni;
        b7->currentAni = b7->nextAni;
        Scene::GetTansformPos(b7->sceneDat, &pos, b7->dat.transformIndex);
        if ((s16)b7->noMoveTicks != 0 || branched) {
            b7->moved.x = 0.0;
            b7->moved.y = 0.0;
            b7->moved.z = 0.0;
        } else {
            b7->moved.x = pos.x - b7->lastPos.x;
            b7->moved.y = pos.y - b7->lastPos.y;
            b7->moved.z = pos.z - b7->lastPos.z;
        }
        if (branched) b7->noMoveTicks = 2;
        else if ((s16)b7->noMoveTicks != 0) b7->noMoveTicks = b7->noMoveTicks - 1;
        b7->lastPos.x = pos.x;
        b7->lastPos.y = pos.y;
        b7->lastPos.z = pos.z;
    }
    return branched;
}

// The current animation's time.
u16 Borg7_GetAniTime(Borg7Header* b7) {
    return b7->sceneDat->aniTime;
}

// Start the model's particle emitters that belong to the current animation.
void Borg7_StartParticles(Borg7Header* b7) {
    u32 count = b7->sceneDat->borg5->dat.ParticleCount;
    if (count != 0 && b7->sceneDat->particleHead) {
        for (u32 i = 0; i < count; i++) {
            SceneData* scene = b7->sceneDat;
            Borg5_particle* emitter = &scene->borg5->dat.ParticleDat[i];
            if ((emitter->flagE & B5PART_0020) && emitter->aniUsed == b7->currentAni) {
                Particle::AllocBorg5Particle(scene->particleHead, scene, emitter);
            }
        }
    }
}

// Draw an animated object's scene. The object's own position is taken out
// while drawing (the caller places it with its matrix).
Gfx* Borg7_Render(Gfx* g, Borg7Header* b7) {
    vec3f pos;
    STACK_PAD(pos);
    sZeroVec.x = sZeroVec.y = sZeroVec.z = 0.0f;
    if (b7->sceneDat) {
        Scene::GetTansformPos(b7->sceneDat, &pos, b7->dat.transformIndex);
        Scene::SetTansformPos(b7->sceneDat, &sZeroVec, b7->dat.transformIndex);
        ComputeSceneMatrices(b7->sceneDat);
        if ((b7->sceneDat->flags & SCENE_0040) == 0 && b7->sceneDat->borg5->dat.borg3P) {
            g = gsAnimationDataMtx(g, b7->sceneDat);
        }
        g = BorgAnimDrawSceneRaw(g, b7->sceneDat);
        Scene::SetTansformPos(b7->sceneDat, &pos, b7->dat.transformIndex);
    }
    return g;
}

// Start an animation channel at its first key frame: copy the key frame's
// values into the channel (one bit of the mask per value).
void StartChannel(Borg6Struct5* channel) {
    float* out = channel->values;
    channel->struct3 = channel->struct2->struct3;
    Borg6Struct3* key = channel->struct2->struct3;
    channel->frame = 1;
    int mask = key->mask;
    float* in = key->values;
    while (mask != 0) {
        u32 bit = mask & 1;
        mask >>= 1;
        if (bit != 0) {
            float f = *in;
            in++;
            *out = f;
        }
        out++;
    }
}

// Apply one animation track's current values (weighted by `weight`).
void ApplyTrack(Borg6Struct4* track, float weight) {
    if (track->struct1->type == 1) ApplyPartTrack(track, weight);
    else ApplyFloatTrack(track, weight);
}

// Apply a track that animates plain float values.
void ApplyFloatTrack(Borg6Struct4* track, float weight) {
    Borg6Struct5* channel = track->struct5;
    u32 mask = track->struct1->channelMask;
    float* value = (float*)track->target;
    while (mask != 0) {
        u32 bit = mask & 1;
        mask = (int)mask >> 1;
        if (bit != 0) {
            *value += *channel->values * weight;
            channel++;
        }
        value++;
    }
}

// Apply a track that animates a model part (rotation, position, scale).
void ApplyPartTrack(Borg6Struct4* track, float weight) {
    Borg5Transform* t = (Borg5Transform*)track->target;
    Borg6Struct5* channel = track->struct5;
    float* value = &t->rot.x;
    u32 mask = track->struct1->channelMask;
    float* extraA = &t->matrices->rotSpeed.x;
    float* extraB = &t->matrices->rotAccel.x;
    int n = 3;
    do {
        n--;
        if (mask & 1) {
            float* in = channel->values;
            *value += in[0] * weight;
            *extraA += in[1] * weight;
            channel++;
            *extraB += in[2] * weight;
        }
        mask = (int)mask >> 1;
        value++;
        extraA++;
        extraB++;
    } while (n != 0);
    n = 3;
    extraA = &t->matrices->posSpeed.x;
    extraB = &t->matrices->posAccel.x;
    do {
        n--;
        if (mask & 1) {
            float* in = channel->values;
            *value += in[0] * weight;
            *extraA += in[1] * weight;
            *extraB += in[2] * weight;
            channel++;
        }
        mask = (int)mask >> 1;
        value++;
        extraA++;
        extraB++;
    } while (n != 0);
    n = 3;
    do {
        n--;
        if (mask & 1) {
            float* in = channel->values;
            *value += in[0] * weight;
            channel++;
        }
        mask = (int)mask >> 1;
        value++;
    } while (n != 0);
}

// Reset the values a track animates (before the tracks are applied again).
void ResetTrackValues(Borg6Struct4* track) {
    u32* value;
    if (track->struct1->type == 1) {
        Borg5Transform* t = (Borg5Transform*)track->target;
        Borg5Struct2* sub = t->matrices;
        value = (u32*)&t->rot;
        sub->posSpeed.x = 0;
        sub->posSpeed.y = 0;
        sub->posSpeed.z = 0;
        sub->posAccel.x = 0;
        sub->posAccel.y = 0;
        sub->posAccel.z = 0;
        sub->rotSpeed.x = 0;
        sub->rotSpeed.y = 0;
        sub->rotSpeed.z = 0;
        sub->rotAccel.x = 0;
        sub->rotAccel.y = 0;
        sub->rotAccel.z = 0;
    }
    else value = (u32*)track->target;
    for (u32 mask = track->struct1->channelMask; mask != 0; mask = (int)mask >> 1) {
        if (mask & 1) *value = 0;
        value++;
    }
}

// Start all channels of a track at their first key frame.
void StartTrackChannels(Borg6Struct4* track) {
    Borg6Struct5* channel = track->struct5;
    for (u32 n = track->struct1->struct2Count; n != 0; n--) {
        StartChannel(channel);
        channel++;
    }
}

// Restart all animations of a scene.
void RestartSceneAnimations(SceneData* scene) {
    Borg6Header* b6 = scene->borg6;
    scene->aniTime = 1;
    if (b6) {
        while (true) {
            Borg6Struct4* track = b6->struct4;
            for (u32 i = b6->dat->struct1Count; i != 0; i--) {
                StartTrackChannels(track);
                track++;
            }
            b6 = b6->link2;
            if (b6 == NULL) break;
        }
    }
}

// Advance a track by one tick: move each channel to its next key frame when
// it is reached, then add the per-tick changes.
// (Parked: the build uses the ROM's own bytes; the C++ attempt is kept below.)
void AdvanceTrack(Borg6Struct4* track) {
    Borg6Struct5* channel = track->struct5;
    for (u32 i = track->struct1->struct2Count; i != 0; i--, channel++) {
        s16 frame = channel->frame;  // (frame numbers are compared signed)
        if (frame == channel->struct2->lastFrame) {
            // the channel's last frame: loop (types 0 to 2)
            switch (channel->struct2->loopType) {
                case 0:
                    StartChannel(channel);
                    break;
                case 1:
                    StartChannel(channel);
                    break;
                case 2:
                    StartChannel(channel);
                    break;
            }
            continue;
        }
        Borg6Struct3* key = channel->struct3;
        key++;
        if ((s16)key->frame == frame) {
            // next key frame: load its values (missing ones become 0, except
            // the ones before the first value it has)
            // (pins, last resort: the ROM keeps value in $v1 and mask in $a1, the other
            // way round from GCC's choice; 10+ shapes and types failed)
            float* value IN_REG("$3") = channel->values;
            int n = 4;
            channel->struct3 = key;
            s32 mask IN_REG("$5") = key->mask;  // (pin: the ROM keeps mask in $a1)
            float* in = key->values;
            if ((mask & 1) == 0) {
                do {
                    value++;
                    n--;
                    mask >>= 1;
                    if (n == 0) break;
                } while ((mask & 1) == 0);
            }
            while (n != 0) {
                if (mask & 1) *value = *in++;
                else *value = 0.0;
                value++;
                n--;
                mask >>= 1;
            }
        }
        // add the per-tick changes
        // (pins, last resort: the ROM reloads the key in $a0 and keeps v in $v1)
        Borg6Struct3* now IN_REG("$4") = channel->struct3;
        float* v IN_REG("$3") = channel->values;
        s16 flags = now->mask;
        float* next = v + 1;
        // (each level steps v and next the same way, even the last: written this way to match)
        if (flags & 2) {
            *v += v[1];
            if (flags & 4) {
                v = next;
                next = v + 1;
                *v += v[1];
                if (flags & 8) {
                    v = next;
                    next = v + 1;
                    *v += v[1];
                }
            }
        }
        channel->frame++;
    }
}

// Advance all animations of a scene by its animation speed, and apply them.
void Scene::Tick(SceneData* scene) {
    if (scene->aniSpeed == 0 || scene->borg6 == NULL) return;
    for (Borg6Header* b6 = scene->borg6; b6 != NULL; b6 = b6->link2) {
        Borg6Struct4* track = b6->struct4;
        for (u32 n = b6->dat->struct1Count; n != 0; n--, track++) {
            for (u32 i = scene->aniSpeed; i != 0; i--) AdvanceTrack(track);
            ResetTrackValues(track);
        }
    }
    for (Borg6Header* b6 = scene->borg6; b6 != NULL; b6 = b6->link2) {
        float weight = b6->weight;
        if (weight != 0.0) {
            Borg6Struct4* track = b6->struct4;
            for (u32 n = b6->dat->struct1Count; n != 0; n--, track++) ApplyTrack(track, weight);
        }
    }
    scene->aniTime += scene->aniSpeed;
}

// Advance an animation's first track by `ticks` ticks, once per track (unused).
void AdvanceFirstTrack(Borg6Header* b6, int ticks) {
    Borg6Struct4* track = b6->struct4;
    for (u32 i = b6->dat->struct1Count; i != 0; i--) {
        for (int j = ticks; j != 0; j--) AdvanceTrack(track);
    }
}

// Draw a scene (ticking its animation first if that hasn't happened this frame).
Gfx* BorgAnimDrawScene(Gfx* g, SceneData* scene) {
    if (!scene->sceneTicked) {
        Scene::Tick(scene);
        ComputeSceneMatrices(scene);
    }
    return BorgAnimDrawSceneRaw(g, scene);
}

// Tick a scene's animation (if that hasn't happened this frame).
void TickSceneAnimation(SceneData* scene) {
    if (!scene->sceneTicked) {
        Scene::Tick(scene);
        ComputeSceneMatrices(scene);
    }
}

// Empty loops (unused).
void EmptyLoops(void) {
    for (u32 i = 0; i < 4; i++) {
        for (u32 j = 0; j < 4; j++) {
        }
    }
}

// Render state while drawing a scene (B = wanted now, A = last sent to the RDP).
struct AnimRenderState {
    SceneData* scene;
    Borg5Data* b5;
    Borg5Transform* b5Trans;
    Borg2Header* b2;
    Borg1Header* b1;
    Borg2Struct* material;  // the material being drawn
    u32 unused18;
    Borg4Header* lights[8];  // the model's lights in use (NULL after the last)
    u32 geometryModeSet, geometryModeClear;
    u32 otherModeH;
    Color32 primColor;
    u32 otherModeL;
    u32 renderMode1, renderMode2;  // the render mode's cycle-1 and cycle-2 halves
    u64 unused58;
};
AnimRenderState gRenderStateSent, gRenderState;  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too

// Reset the render state to the defaults of gDefaultRenderModeDL and send that list.
Gfx* ResetRenderState(Gfx* g) {
    gRenderState.geometryModeClear = G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR;
    gRenderState.geometryModeSet = G_ZBUFFER | G_SHADE | G_CULL_BACK | G_LIGHTING | G_SHADING_SMOOTH;
    gRenderState.primColor.R = 0;
    gRenderState.primColor.G = 0;
    gRenderState.primColor.B = 0;
    gRenderState.primColor.A = 0;
    gRenderState.otherModeL = 0;
    gRenderState.renderMode1 = G_RM_RA_ZB_OPA_SURF;
    gRenderState.renderMode2 = G_RM_RA_ZB_OPA_SURF2;
    gRenderState.b1 = NULL;
    gRenderState.otherModeH = G_TF_BILERP;
    gSPDisplayList(g++, gDefaultRenderModeDL);
    gRenderStateSent = gRenderState;
    return g;
}

// Set the geometry mode, texture and colour combiner for the current material.
Gfx* setStaticMode(Gfx* g) {
    if (!g) {
        CRASH("./src/borganim.cpp", "SetStaticMode() !g");
    }
    u32 geoMode = G_SHADE;
    u32 flag = gRenderState.material->flags;
    if (!(flag & B2S_NoZBuff)) geoMode = G_SHADE | G_ZBUFFER;
    if (flag & B2S_SmoothShade) geoMode |= G_SHADING_SMOOTH;
    if (flag & B2S_CullBack) geoMode |= G_CULL_BACK;
    if (!(flag & B2S_Lighting)) geoMode |= G_LIGHTING;
    if (gRenderState.b1) {
        u32 filter = ((flag & B2S_TextFilt) == 0) << (G_MDSFT_TEXTFILT + 1);
        if (flag & B2S_0001) {
            // environment mapping: generated texture coordinates
            geoMode |= G_TEXTURE_GEN;
            if (flag & B2S_LinText) geoMode |= G_TEXTURE_GEN_LINEAR;
            gSPTexture(g++, gRenderState.b1->dat->Width << 6, gRenderState.b1->dat->Height << 6,
                       gRenderState.b1->dat->lods, 0, G_ON);
        } else {
            // the number of mipmap levels (one less with a detail texture)
            u16 lods;
            if (gRenderState.b1->dat->flag & B1_TDDetail) lods = (s8)gRenderState.b1->dat->lods - 1;
            else lods = (s8)gRenderState.b1->dat->lods;
            gSPTexture(g++, 0x8000, 0x8000, lods, 0, G_ON);
        }
        gDPSetTextureFilter(g++, filter);
        gDPSetCombine(g++, 0x127E03, 0xFF0FF3FF);
        g = loadTextureImage(g, gRenderState.b1, gRenderState.material);
    } else {
        gDPSetCombine(g++, 0xFFFE03, 0xFF0E79FF);
    }
    gSPLoadGeometryMode(g++, 0);
    gSPSetGeometryMode(g++, geoMode);
    gDPSetCycleType(g++, G_CYC_2CYCLE);
    gRenderStateSent = gRenderState;
    return g;
}

// Set the render mode (opaque, transparent, fog) and the primitive colour
// for the current material and the scene's colour.
Gfx* SetRenderModeAndColor(Gfx* gfx) {
    u32 c1;
    u8 r, g, b, a;
    u32 c0 = G_RM_PASS;
    if (gRenderState.b1 != NULL) {
        r = gRenderState.scene->colorFloats.x * 255.0f;
        g = gRenderState.scene->colorFloats.y * 255.0f;
        b = gRenderState.scene->colorFloats.z * 255.0f;
        a = gRenderState.scene->colorFloats.w *
            ((1.0f - gRenderState.material->tint.w) * (1.0f - gRenderState.b2->dat->alpha)) * 255.0f;
        if (a >= 0xFF) {
            if (gRenderState.b1->dat->flag & B1_Flag20) {
                s16 type = gRenderState.b1->dat->type;
                if (type != B1_IA16 && type != B1_IA8 && type != B1_RGBA32) {
                    c1 = 0x113078;
                    goto set;
                }
            } else {
                c1 = 0x112078;
                goto set;
            }
        }
    } else {
        r = (int)(gRenderState.scene->colorFloats.x * gRenderState.material->tint.x * 255.0f);
        g = (int)(gRenderState.scene->colorFloats.y * gRenderState.material->tint.y * 255.0f);
        b = (int)(gRenderState.scene->colorFloats.z * gRenderState.material->tint.z * 255.0f);
        a = (int)(gRenderState.scene->colorFloats.w *
                  ((1.0f - gRenderState.material->tint.w) * (1.0f - gRenderState.b2->dat->alpha)) * 255.0f);
        c1 = 0x112078;
        if (a >= 255) goto set;
    }
    c1 = 0x1049D8;
set:
    if (gRenderState.scene->flags & SCENE_0100) {
        gSPSetGeometryMode(gfx++, G_FOG);
        gDPSetFogColor(gfx++, gRenderState.scene->fogColor.R, gRenderState.scene->fogColor.G,
                       gRenderState.scene->fogColor.B, gRenderState.scene->fogColor.A);
        // (c0 is set before the fog position, as in the original: written this way to match)
        c0 = G_RM_FOG_SHADE_A;
        gSPFogPosition(gfx++, gRenderState.scene->fogMin, gRenderState.scene->fogMax);
    }
    gDPSetRenderMode(gfx++, c0, c1);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    return gfx;
}

// Set the camera position used for lighting (unused).
void SetLightCameraPos(vec3f* v) {
    gLightCameraPos.x = v->x;
    gLightCameraPos.y = v->y;
    gLightCameraPos.z = v->z;
}

// Load a scene's camera projection matrix (and remember the camera position).
Gfx* gsAnimationDataMtx(Gfx* g, SceneData* scene) {
    u32 buffer = scene->perspNormIndex & 1;
    Borg5Data* model = &scene->borg5->dat;
    if (model->borg3P) {
        gLightCameraPos.x = scene->matrixB[3][0];
        gLightCameraPos.y = scene->matrixB[3][1];
        gLightCameraPos.z = scene->matrixB[3][2];
        Borg3Header* b3 = model->borg3P;
        gSPMatrix(g++, b3->dat.mtx_ + buffer, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
        gSPPerspNormalize(g++, b3->perspnorm[buffer]);
    }
    return g;
}

// MIN and MAX as the original wrote them (an argument can be worked out twice,
// which the ROM's code shows); the light colours use MAX(0, MIN(...)).
#define DSR_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define DSR_MAX(a, b) (((a) > (b)) ? (a) : (b))

// Written this way to match the original (found from the ROM): each local in its own block
//   (padded 64-byte slots in the ROM's order), one shared loop counter `n`, MAX(0, MIN(..))
//   clamps with the colour product inside the macro, buffer read first, the ANITEXTURE case
//   first and falling into LOADTEXTURE, the billboard branch first, the scale read before
//   row 3 and the 3x3 part scaled first, positive `alpha < 1.0f` tests, an int light number,
//   n-- placed as in the ROM. The light setup's register pins and empty asms (outside round
//   twenty) give the ROM's extra scene reload and light-count copy.
// PORT (P1): a model's request for a display list its material doesn't have (logged once per material and list).
static void Port_AnimMissingList(s32 file, int list, int count) {
    static s32 sSeen[32][2];
    static int sSeenCount = 0;
    for (int i = 0; i < sSeenCount; i++)
        if (sSeen[i][0] == file && sSeen[i][1] == list) return;
    if (sSeenCount < 32) {
        sSeen[sSeenCount][0] = file;
        sSeen[sSeenCount][1] = list;
        sSeenCount++;
    }
    Port_Log("borg: material %d asked for display list %d of %d: skipped (the ROM's data)", (int)file, list, count);
}

// Draw a scene's model: set up the lights (the model's own Borg 4 lights,
// the scene's lights, or plain white), then run the model's instructions
// (load texture, load matrix, load vertices, draw a display list).
Gfx* BorgAnimDrawSceneRaw(Gfx* g, SceneData* scene) {
    u32 buffer = scene->perspNormIndex & 1;
    Borg5Header* b5 = scene->borg5;
    gRenderState.scene = scene;
    gRenderState.b2 = NULL;
    gRenderState.b1 = NULL;
    gRenderState.material = NULL;
    gRenderState.b5 = &b5->dat;
    Borg5Transform* t = b5->dat.transforms;
    if (gRenderState.b5->borg3P) t++;  // skip the camera
    int i = 0;
    int n;  // one counter for every loop below

    // written this way to match the original: the flags are pinned to $a0 for both light
    // tests, and an empty asm (no code) that says $a2 is lost makes GCC load `scene` again
    // for the light count
    u32 flags = scene->flags;
    if (flags & SCENE_8000) {
        if (scene->currLights != 0) {
            // the scene's lights, then the ambient light
            int lightCount[7] = {1, 2, 3, 4, 5, 6, 7};
            STACK_PAD(lightCount);
            n = 0;
            if ((s32)scene->currLights > 0) {
                do {
                    gSPLight(g++, &gRenderState.scene->DirLights[n], n + 1);
                    n++;
                } while (n < (s32)gRenderState.scene->currLights);
            }
            gSPLight(g++, &gRenderState.scene->envLight, n + 1);
            gSPNumLights(g++, lightCount[n - 1]);
            gRenderState.scene->currLights = 0;
        } else {
            gSPLight(g++, &gBlackLight, 1);
            gSPLight(g++, &gRenderState.scene->envLight, 2);
            gSPNumLights(g++, 1);
        }
    } else {
        int count = gRenderState.b5->borg4Count;
        // written this way to match the original: the mask is pinned to $v0, and an empty asm
        // (no code) makes GCC copy the count into another variable before testing it
        int tested;
        u32 masked = flags & SCENE_0080;
        // PORT: plain C++ (was a GCC statement expression, which T2 had already emptied of its asm);
        // the || still sets tested only when masked is 0
        if (masked || (tested = count) == 0) {
            gSPLight(g++, &gBlackLight, 1);
            gSPLight(g++, &gWhiteLight, 2);
            gSPNumLights(g++, 1);
        } else {
            // the model's own lights: direction from the light's part, colour
            // from the light times the part's scale (both clamped to 0..1)
            Borg4Header** lights = gRenderState.b5->borg4p;
            n = tested;
            do {
                vec3f scale;
                STACK_PAD(scale);
                MtxF_t* world = &t->matrices->mfs[1];
                scale.x = DSR_MAX(0.0f, DSR_MIN(1.0f, t->scale.x));
                scale.y = DSR_MAX(0.0f, DSR_MIN(1.0f, t->scale.y));
                scale.z = DSR_MAX(0.0f, DSR_MIN(1.0f, t->scale.z));
                float r = DSR_MAX(0.0f, DSR_MIN((*lights)->dat.red * scale.x, 1.0f));
                float gr = DSR_MAX(0.0f, DSR_MIN((*lights)->dat.green * scale.y, 1.0f));
                float b = DSR_MAX(0.0f, DSR_MIN((*lights)->dat.blue * scale.z, 1.0f));
                Light_t* light = &(*lights)->dat.l[buffer].l;
                light->dir[0] = (*world)[2][0] * 90.0f;
                light->dir[1] = (*world)[2][1] * 90.0f;
                light->dir[2] = (*world)[2][2] * 90.0f;
                (*lights)->dat.l[buffer].l.col[0] = (*lights)->dat.l[buffer].l.colc[0] = r * 255.0f;
                (*lights)->dat.l[buffer].l.col[1] = (*lights)->dat.l[buffer].l.colc[1] = gr * 255.0f;
                (*lights)->dat.l[buffer].l.col[2] = (*lights)->dat.l[buffer].l.colc[2] = b * 255.0f;
                n--;
                gRenderState.lights[i] = *lights;
                lights++;
                t++;
                i++;
            } while (n != 0);
            if (gRenderState.b5->borg4Count == 1) {
                gSPLight(g++, &gRenderState.b5->borg4p[0]->dat.l[buffer], 2);
                gSPLight(g++, &gBlackLight, 1);
            } else {
                lights = gRenderState.b5->borg4p;
                n = gRenderState.b5->borg4Count;
                int k = 1;
                while (n != 0) {
                    gSPLight(g++, &(*lights)->dat.l[buffer], k);
                    k++;
                    n--;
                    lights++;
                }
            }
            // i counts the ambient light too
            switch (i) {
                case 1: gSPNumLights(g++, NUMLIGHTS_0); break;
                case 2: gSPNumLights(g++, NUMLIGHTS_1); break;
                case 3: gSPNumLights(g++, NUMLIGHTS_2); break;
                case 4: gSPNumLights(g++, NUMLIGHTS_3); break;
                case 5: gSPNumLights(g++, NUMLIGHTS_4); break;
                case 6: gSPNumLights(g++, NUMLIGHTS_5); break;
                case 7: gSPNumLights(g++, NUMLIGHTS_6); break;
                case 8: gSPNumLights(g++, NUMLIGHTS_7); break;
            }
        }
    }
    for (n = i; n < 8; n++) {
        gRenderState.lights[n] = NULL;
    }

    g = ResetRenderState(g);
    u16* instruction = gRenderState.b5->instructions;
    for (n = gRenderState.b5->instructionCount; n != 0; n--, instruction++) {
        s16 op = (s16)*instruction >> 8;
        u32 arg = *instruction & 0xFF;
        switch (op) {
            case B5INST_ANITEXTURE:
                CRASH("BorgAnimDrawSceneRaw()", "We are not using animated textures on this project :)");
                // (no break: the crash never returns; the ROM runs on into the next case)
            case B5INST_LOADTEXTURE:
                if (arg == 0xFF) {
                    gRenderState.b1 = NULL;
                    gSPTexture(g++, 0, 0, 0, 0, 0);
                } else {
                    gRenderState.b1 = gRenderState.b5->borg1p[arg];
                    g = PrepareTexture(g, gRenderState.b1, buffer);
                }
                break;
            case B5INST_MATRIX: {
                Borg5Transform* part = gRenderState.b5->transforms + arg;
                gRenderState.b5Trans = part;
                if ((part->flag & 2) == 0) {
                    Borg5Struct2* sub = part->matrices;
                    MtxF_t* matrix = &sub->mfs[0];
                    if (part->flag & 0x200) {
                        // a part that always faces the camera (a billboard)
                        MtxF_t* world = &sub->mfs[1];
                        vec3f dir;
                        STACK_PAD(dir);
                        MtxF_t align;
                        dir.x = (*world)[3][0] - gLightCameraPos.x;
                        dir.y = (*world)[3][1] - gLightCameraPos.y;
                        dir.z = (*world)[3][2] - gLightCameraPos.z;
                        Vec3Normalize(&dir);
                        guAlignF(align, part->rot.z, dir.x, dir.y, dir.z);
                        CLEAR(matrix);
                        (*matrix)[0][0] = part->scale.x * gRenderState.scene->scalar.x;
                        (*matrix)[1][1] = part->scale.y * gRenderState.scene->scalar.y;
                        (*matrix)[2][2] = part->scale.z * gRenderState.scene->scalar.z;
                        (*matrix)[3][0] = (*world)[3][0];
                        (*matrix)[3][1] = (*world)[3][1];
                        (*matrix)[3][2] = (*world)[3][2];
                        (*matrix)[3][3] = 1.0f;
                        guMtxCatF(align, *matrix, *matrix);
                    } else {
                        MTXCPY(matrix, &sub->mfs[1]);
                    }
                    // positions are stored 16 times bigger; scale by the vertices' scale
                    // (the scale is read first and the 3x3 part scaled before row 3, as in the original)
                    float scale = gRenderState.b2->dat->scale;
                    (*matrix)[0][0] *= scale;
                    (*matrix)[1][0] *= scale;
                    (*matrix)[2][0] *= scale;
                    (*matrix)[0][1] *= scale;
                    (*matrix)[1][1] *= scale;
                    (*matrix)[2][1] *= scale;
                    (*matrix)[0][2] *= scale;
                    (*matrix)[1][2] *= scale;
                    (*matrix)[2][2] *= scale;
                    (*matrix)[3][0] *= 16.0f;
                    (*matrix)[3][1] *= 16.0f;
                    (*matrix)[3][2] *= 16.0f;
                    memcpy(&gRenderState.b2->someMtx, matrix, sizeof(MtxF_t));
                    guMtxF2L(*matrix, &gRenderState.b5Trans->matrices->mtxs[buffer]);
                    gRenderState.b5Trans->flag |= 2;
                }
                gSPMatrix(g++, gRenderState.b5Trans->matrices->mtxs + buffer, G_MTX_LOAD);
                break;
            }
            case B5INST_LOADVERTS:
                gRenderState.b2 = gRenderState.b5->borg2p[arg];
                gSPSegment(g++, 0xA, osVirtualToPhysical(gRenderState.b2->dat->vertlist2));
                gSPSegment(g++, 0xE, osVirtualToPhysical(gRenderState.b2->dat->vertlist));
                break;
            case B5INST_B2DLIST: {
                Borg2Data* material = gRenderState.b2->dat;
                // PORT (P1, B24?): a model can ask a material for a display list it doesn't have: Terminor's cell
                // (13, 5) (the shop STTE06's) asks materials 5243 and 5244 (two lists each) for lists 2-4. The ROM
                // reads dsplists[arg] before its own check below, so it took the word after the table (a material's
                // flags, 0x305C) as a display list: on PC garbage, a crash. The list doesn't exist: skip the draw.
                if ((int)arg >= material->dsplistcount) {
                    Port_AnimMissingList(gRenderState.b2->head.index, (int)arg, material->dsplistcount);
                    break;
                }
                Gfx* list = material->dsplists[arg];
                // skip empty lists, hidden parts and fully transparent materials
                if (list == NULL) break;
                if (list->words.w0 == sEndDL.words.w0 && list->words.w1 == sEndDL.words.w1) break;
                bool shown = !(material->hidden & 1);
                if (!shown) break;
                gRenderState.material = material->materials + arg;
                if (gRenderState.material == NULL || !(material->alpha < 1.0f) ||
                    !(gRenderState.material->tint.w < 1.0f)) break;
                if ((int)arg >= material->dsplistcount) {
                    char message[128];
                    sprintf(message, "INVALID BORG SCENE\nop >= n op: %i n: %i", material->dsplistcount, arg);
                    CRASH("Anim.cpp", message);   // PORT: CRASH (with the message) rather than the bare ManualCrash
                }
                if (gRenderState.b2->dlistSet[arg]) {
                    // build this material's render-state display list once
                    Gfx* end = setStaticMode(gRenderState.b2->dlist[arg]);
                    gSPEndDisplayList(end);
                    gRenderState.b2->dlistSet[arg] = 0;
                }
                gSPDisplayList(g++, osVirtualToPhysical(gRenderState.b2->dlist[arg]));
                g = SetRenderModeAndColor(g);
                if (gRenderState.material->flags & B2S_0001) {
                    // environment-mapped: reflection from the camera
                    Mtx lookat;
                    guLookAtReflect(&lookat, gRenderState.b2->lookat[0] + buffer, scene->matrixB[3][0],
                                    scene->matrixB[3][1], scene->matrixB[3][2],
                                    gRenderState.b5Trans->matrices->mfs[1][3][0],
                                    gRenderState.b5Trans->matrices->mfs[1][3][1],
                                    gRenderState.b5Trans->matrices->mfs[1][3][2], 0.0, 1.0f, 0.0);
                    gSPLookAt(g++, gRenderState.b2->lookat[0] + buffer);
                }
                gSPDisplayList(g++, osVirtualToPhysical(list));
                break;
            }
        }
    }
    scene->sceneTicked = false;
    scene->perspNormIndex ^= 1;
    gRenderState.b5 = NULL;
    return g;
}

// Does nothing (the ROM: jr ra). PORT: no parameter, as n64Borg.h declares it and App.cpp calls it.
void NOOP_800a2448() {
}

// Return the display list unchanged.
Gfx* ret_A0(Gfx* g) {
    return g;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/borg_Anim.inc"
