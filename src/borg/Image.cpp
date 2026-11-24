// =============================================================================
// Borg asset system: type 8, images (2D pictures)
//
// A Borg 8 file is a 2D picture: format, width, height, an optional palette
// and the pixels. Menus, fonts, logos and portraits are Borg 8 images.
// This file loads and frees them, and draws them as textured rectangles
// (N64BorgImageDraw cuts a big picture into strips that fit in the RDP's
// 4 KB texture memory). DrawRectangle draws a plain coloured rectangle.
// Positions are given for a 320x240 screen; borg8DlistInit sets the scale
// for the real screen size.
// (The original file name was ./src/n64BorgImage.cpp.)
//
// Used by: widgets, fonts, splash screens, menus, the Borg loader.
//
// ROM: 0x9B300-0x9DB90 (Rev 1)
//
// All 9 functions match.
// =============================================================================
// BUILD: n64borg/Image 9b300

#include "globals.h"
#include "port/image2d.h"   // PORT: the 2D texture filter toggle (stage F)
#include "port/picture.h"   // PORT: full-width rectangles span a wide window (stage H2)
#include "port/gfx_readback.h"   // PORT: the pause snapshot at the render resolution (U38)

// PORT: libultraship's gbi.h has the F3DEX2 commands, so the game's own encodings are gone: its
// F3DEX2 gSPSetOtherMode (which this file used to redefine) is the same layout, and the three
// commands below are libultraship's, giving the same words as the game's hand-built ones.
// G_GEOMETRYMODE clearing every mode (was gDPNoParam(pkt, 0xD9)).
#define gSPClearAllGeometryMode(pkt) gSPLoadGeometryMode(pkt, 0)
// G_TEXTURE turning texturing off (was gDPNoParam(pkt, 0xD7)).
#define gSPTextureOff(pkt) gSPTexture(pkt, 0, 0, 0, 0, G_OFF)
// a G_SETCOMBINE command given as its two words (the first includes the command byte, 0xFC,
// which gDPSetCombine adds itself; was written word by word)
#define gDPSetCombineWords(pkt, word0, word1) gDPSetCombine(pkt, (word0) & 0xFFFFFF, word1)

// screen size / 320x240 (set by borg8DlistInit)
float sImageHScale;  // PORT: was extern (N64 data block). initial values from ROM 0xE55E0, filled at start-up (port/data_image.h)
float sImageVScale;  // PORT: was extern (N64 data block). initial values from ROM 0xE55E4, filled at start-up (port/data_image.h)
// an 8x8 white I4 texture for plain rectangles
u8 fade_texture[88];  // PORT: was extern (N64 data block). initial values from ROM 0xE55E8, filled at start-up (port/data_image.h) (size from the N64 layout)

// Attach loaded image data to its header (nothing to do: the data is in the header).
u8 borg8_func_b(void* header, void* data) {
    return false;
}

// Set up a freshly loaded image: its palette and pixel pointers are offsets.
void borg8_func_a(Borg8Header* header) {
    if (header->dat.format == BORG8_CI8 || header->dat.format == BORG8_CI4) {
        header->dat.palette = (u16*)((uintptr_t)header->dat.palette + (uintptr_t)&header->dat);
    } else {
        header->dat.palette = NULL;
    }
    header->dat.offset = (void*)((uintptr_t)header->dat.offset + (uintptr_t)&header->dat);
}

// Free an image (an unused copy of borg8_free).
void borg8_free_ofunc(Borg8Header* header) {
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header, 143);
    } else {
        dec_borg_count(header->head.index);
    }
    borg_mem[8] -= memBefore - get_memUsed();
    borg_count[8]--;
}

// Load Borg 8 image `index` (see the BORG8_* numbers), as a private copy.
Borg8Header* loadBorg8(u32 index) {
    setBorgFlag();
    return (Borg8Header*)getBorgItem(index);
}

// Set up the RDP for 2D drawing; called before most image draws.
// flag bit 2: transparent (blend with the frame buffer), bit 4: use the
// primitive colour's alpha. width/height: the real screen size.
Gfx* borg8DlistInit(Gfx* gfx, u16 flag, u16 width, u16 height) {
    sImageHScale = width / (float)SCREEN_WIDTH;
    sImageVScale = height / (float)SCREEN_HEIGHT;
    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);
    gDPPipelineMode(gfx++, G_PM_1PRIMITIVE);
    gDPSetColorDither(gfx++, 0);
    gDPSetAlphaDither(gfx++, 0);
    gDPSetTexturePersp(gfx++, G_TP_NONE);
    gDPSetTextureLOD(gfx++, G_TL_TILE);
    gDPSetTextureFilter(gfx++, G_TF_BILERP);
    gDPSetTextureConvert(gfx++, G_TC_FILT);
    gDPSetTextureDetail(gfx++, G_TD_CLAMP);
    gDPSetCombineKey(gfx++, G_CK_NONE);
    gSPClearAllGeometryMode(gfx++);
    gSPTextureOff(gfx++);
    if (flag & 2) {
        gDPSetRenderMode(gfx++, G_RM_XLU_SURF2, G_BL_CLR_MEM << 22);
    } else {
        gDPSetRenderMode(gfx++, G_RM_OPA_SURF2, G_RM_PASS);
    }
    // the colour combiner: texture * primitive colour (with or without alpha)
    if (flag & 4) {
        gDPSetCombineWords(gfx++, 0xFC119623, 0xFF2FFFFF);
    } else {
        gDPSetCombineWords(gfx++, 0xFCFFFFFF, 0xFFFCF279);
    }
    return gfx;
}

// Draw the part (xOff, yOff)-(h, v) of `borg8` at (x, y) on the 320x240
// screen, scaled by (xScale, yScale) and tinted with the colour. The picture
// is loaded in strips of rows that fit in texture memory.
// PORT: an image's right or bottom edge (10.2 fixed point, the game's screen pixels) rounded up to a whole pixel.
// The game places images at fractional positions (its scaling), but the N64 drew whole pixels of a 320x240 screen:
// between an image ending at 199.25 and one starting at 200 there was no row left uncovered. Fast3D draws at the
// window's resolution, so that strip stayed empty and the scene showed through as a thin line (the top of the
// cinematic caption box, under its gradient: A5 G5). Only the right edges and an image's last bottom edge are
// rounded: rounding the strips' bottoms would draw a translucent image's row twice where two strips meet.
static inline s32 PortRectEnd(float v) {
    s32 end = (s32)v;
    if ((float)end < v) end++;
    return (end + 3) & ~3;
}

Gfx* N64BorgImageDraw(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v,
                      float xScale, float yScale, u8 red, u8 green, u8 blue, u8 alpha) {
    // written this way to match the original: the declaration order fixes GCC's pseudo-register numbers,
    // and those decide the order of the stack slots of the spilled temporaries (left must be the first
    // local, fmt the fourteenth, bitmap before dsdx before dtdy, visW before width before lastRows)
    s32 left, visW;
    u32 visH;
    s32 width, width4;
    void* bitmap;
    s32 dsdx, dtdy;
    float top, stripH;
    u32 row, rows, lastRows;
    u16 fmt;
    u32 pad;
    u32 i, strips, rowBytes;
    // written this way to match the original: the scale parameters are scaled in place (a variable that
    // is assigned twice is not "launched" by the scheduler, so its load stays early), and top is computed
    // last, which moves the xOff load early enough for xOff to live in $fp
    // PORT (stage F): the 2D texture filter (port/image2d.h) for the kind the caller tagged; untagged draws (the
    // sky) are smooth. Crisp: point sampling for this image's rectangles, then borg8DlistInit's bilinear back.
    // (the pause snapshot is a photo by its own mark, port/picture.h: its header is freed and made again every pause,
    // so a pointer list would fill with dead entries — H3k)
    Port_Image2DKind portKind = (Port_Image2DIsPhoto(borg8) || Port_PictureIsSnapshot(borg8)) ? PORT_2D_PHOTO
                                                                                               : Port_Image2DCurrentKind();
    Port_Image2DFilter portFilter = Port_Image2DFilterFor(portKind);
    // PORT (HD pictures, borg8.h): a picture redrawn at k times the size has its own filter choice (smooth) and its
    // own draw, after the wide-window step below
    int portHD = Borg8_PortScale(&borg8->dat);
    if (portHD > 1) portFilter = Port_Image2DHDFilterFor(portKind);
    Port_Image2DCountDraw(portKind, portFilter);
    if (portFilter == PORT_2D_SHARP) {   // F2: drawn from a k-times copy (nullptr: this way after all)
        Gfx* sharp = Port_Image2DDrawSharp(g, borg8, x, y, xOff, yOff, h, v, xScale, yScale, red, green, blue, alpha);
        if (sharp) return sharp;
    }
    if (portFilter == PORT_2D_CRISP) gDPSetTextureFilter(g++, G_TF_POINT);
    // PORT (stage H3): the pause menu's pages are 4:3 pictures; in a wide window they stay 4:3, centred, with the
    // paused world behind them (a scroll held up in the middle of the view). The one picture stretched across the
    // window is that world: the pause snapshot (kind PICTURE, a photo-like read-back the game owns), as it is only a
    // dimmed backdrop. (Tiling or stretching the pages' margins showed as streaks or lines: tried and dropped.)
    // H5: a band (a pixel or gradient image drawn from the left edge across the screen: the caption and dialogue
    // boxes' backgrounds) is stretched across the window too; any other rectangle moves by the side scope's shift
    // (the combat portraits, a box's portrait and text: port/picture.h). In wide every rectangle is the wide kind
    // (its coordinates may lie past the 4:3 edges).
    bool portWide = Port_PictureWideExtra() > 0.0f;
    if (portWide && x == 0.0f && xOff == 0 &&
        ((Port_PictureIsSnapshot(borg8) && h == borg8->dat.Width) ||
         (borg8->dat.Width <= 16 && (float)(h - xOff) * xScale >= 300.0f))) {
        float drawn = (float)(h - xOff) * xScale;
        x -= Port_PictureWideExtra();
        xScale *= (drawn + 2.0f * Port_PictureWideExtra()) / drawn;
    } else if (portWide) {
        x += Port_PictureSideShift();
    }
    if (portHD > 1) {   // PORT (HD pictures): from the picture's own k-times pixels, into the same rectangle
        Gfx* hd = Port_Image2DDrawHD(g, borg8, x, y, xOff, yOff, h, v, xScale, yScale, red, green, blue, alpha, portWide);
        if (hd) {
            if (portFilter == PORT_2D_CRISP) gDPSetTextureFilter(hd++, G_TF_BILERP);
            return hd;
        }
        // (nullptr: a header the converter would have refused; the strips below would read k times too little of it)
        if (portFilter == PORT_2D_CRISP) gDPSetTextureFilter(g++, G_TF_BILERP);
        return g;
    }
    if (portFilter == PORT_2D_UPSCALED) {   // PORT: from a copy enlarged 4 times by the filter (nullptr: smooth, below)
        Gfx* up = Port_Image2DDrawUpscaled(g, borg8, x, y, xOff, yOff, h, v, xScale, yScale, red, green, blue, alpha, portWide);
        if (up) return up;
    }
    // (the strips' rectangles: the wide kind takes a left edge past 0, which the ordinary one clamps away)
#define PORT_TEXRECT(pkt, xl, yl, xh, yh, dsdx, dtdy)                                                              \
    _DW({                                                                                                          \
        if (portWide) gSPWideTextureRectangle(pkt, (s32)(xl), (s32)(yl), (s32)(xh), (s32)(yh), 0, 0, 0, dsdx, dtdy) \
        else gSPScisTextureRectangle(pkt, (s16)(xl), (s32)(yl), (xh), (yh), 0, 0, 0, dsdx, dtdy);                  \
    })
    xScale *= sImageHScale;
    bitmap = borg8->dat.offset;
    width = borg8->dat.Width;
    yScale *= sImageVScale;
    visW = h - xOff;
    visH = v - yOff;
    gDPPipeSync(g++);
    gDPSetPrimColor(g++, 0, 0, red, green, blue, alpha);
    row = yOff;
    width4 = (float)(s32)visW * xScale * 4.0f;
    left = x * sImageHScale * 4.0f;
    dsdx = 1024.0f / xScale;
    dtdy = 1024.0f / yScale;
    top = y * sImageVScale * 4.0f;
    // PORT (U38): the pause snapshot with a copy kept at the render resolution (port/gfx_readback.h): one load of the
    // whole picture and one rectangle. Fast3D shows the kept copy for the pixels' address (libultraship's frame
    // buffer textures), and a strip's load starts past that address, so the strips would miss it; the part
    // (xOff, yOff)-(h, v) is picked by the rectangle's texture start instead. The copy is the frame as it was drawn
    // (in a wide window the whole wide frame, which the stretched rectangle covers).
    if (Port_PictureIsSnapshot(borg8) && Port_GfxIsKeptFrame(bitmap)) {
        s32 fullH = borg8->dat.Height;
        s32 right = PortRectEnd(left + width4);
        s32 bottom = PortRectEnd(top + (float)visH * yScale * 4.0f);
        gDPSetTextureLUT(g++, G_TT_NONE);
        gDPLoadTextureTile(g++, bitmap, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, fullH, 0, 0, width - 1, fullH - 1, 0,
                           G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
        gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (width - 1) << G_TEXTURE_IMAGE_FRAC,
                       (fullH - 1) << G_TEXTURE_IMAGE_FRAC);
        if (portWide) {
            gSPWideTextureRectangle(g++, left, (s32)top, right, bottom, 0, xOff << 5, yOff << 5, dsdx, dtdy);
        } else {
            gSPScisTextureRectangle(g++, (s16)left, (s32)top, right, bottom, 0, xOff << 5, yOff << 5, dsdx, dtdy);
        }
        if (portFilter == PORT_2D_CRISP) gDPSetTextureFilter(g++, G_TF_BILERP);
        return g;
    }
    // i, strips and rowBytes are shared by all cases (written this way to match the original: the shared
    // counter and strip count outrank the per-case values in register allocation)
    switch (borg8->dat.format) {
        case BORG8_RBGA32: {
            // pad the row to a 2-pixel (8-byte) boundary
            if (visW < 2) {
                pad = 2 - visW;
            } else if (visW & 1) {
                pad = 2 - (visW & 1);
            } else {
                pad = 0;
            }
            rowBytes = (visW + pad) * 4;
            rows = 0x1000 / rowBytes - 1;
            strips = visH / rows;
            lastRows = visH - strips * rows;
            if (lastRows == 0) {
                strips--;
                lastRows = rows;
            }
            stripH = (float)rows * yScale * 4.0f;
            gDPSetTextureLUT(g++, G_TT_NONE);
            for (i = 0; i < strips; i++) {
                // written this way to match the original (in every load): GCC's fold turns
                // `xOff + (visW - 1)` into `(xOff - 1) + visW`, so `xOff - 1` comes first
                gDPLoadTextureTile(g++, bitmap, G_IM_FMT_RGBA, G_IM_SIZ_32b, width, 0,
                                   xOff, row, xOff + (visW - 1), row + rows, 0,
                                   G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                               (rows) << G_TEXTURE_IMAGE_FRAC);
                PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), top + stripH, dsdx, dtdy);
                top += stripH;
                row += rows;
            }
            // written this way to match the original (in every case): the last strip's height goes
            // into stripH and its rectangle uses `top + stripH`, so GCC does not merge the loop's
            // `top += stripH` with the rectangle's sum (the original adds twice per strip)
            stripH = (float)lastRows * yScale * 4.0f;
            gDPLoadTextureTile(g++, bitmap, G_IM_FMT_RGBA, G_IM_SIZ_32b, width, 0,
                               xOff, row, xOff + (visW - 1), row + (lastRows - 1), 0,
                               G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                           (lastRows - 1) << G_TEXTURE_IMAGE_FRAC);
            PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), PortRectEnd(top + stripH), dsdx, dtdy);
            break;
        }
        case BORG8_RGBA16:
        case BORG8_IA16: {
            // pad the row to a 4-pixel (8-byte) boundary
            if (visW < 4) {
                pad = 4 - visW;
            } else if (visW & 3) {
                pad = 4 - (visW & 3);
            } else {
                pad = 0;
            }
            rowBytes = (visW + pad) * 2;
            rows = 0x1000 / rowBytes - 1;
            strips = visH / rows;
            lastRows = visH - strips * rows;
            if (lastRows == 0) {
                strips--;
                lastRows = rows;
            }
            stripH = (float)rows * yScale * 4.0f;
            fmt = G_IM_FMT_IA;
            if (borg8->dat.format == BORG8_RGBA16) fmt = G_IM_FMT_RGBA;
            gDPSetTextureLUT(g++, G_TT_NONE);
            for (i = 0; i < strips; i++) {
                gDPLoadTextureTile(g++, bitmap, fmt, G_IM_SIZ_16b, width, 0,
                                   xOff, row, xOff + (visW - 1), row + rows, 0,
                                   G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                               (rows) << G_TEXTURE_IMAGE_FRAC);
                PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), top + stripH, dsdx, dtdy);
                top += stripH;
                row += rows;
            }
            stripH = (float)lastRows * yScale * 4.0f;
            gDPLoadTextureTile(g++, bitmap, fmt, G_IM_SIZ_16b, width, 0,
                               xOff, row, xOff + (visW - 1), row + (lastRows - 1), 0,
                               G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                           (lastRows - 1) << G_TEXTURE_IMAGE_FRAC);
            PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), PortRectEnd(top + stripH), dsdx, dtdy);
            break;
        }
        case BORG8_CI8:
        case BORG8_IA8:
        case BORG8_I8: {
            // pad the row to an 8-pixel (8-byte) boundary
            if (visW < 8) {
                pad = 8 - visW;
            } else if (visW & 7) {
                pad = 8 - (visW & 7);
            } else {
                pad = 0;
            }
            rowBytes = visW + pad;
            // a CI8 image shares TMEM with its palette, so its strips may only use half of it
            rows = ((borg8->dat.format == BORG8_CI8) ? 0x800 : 0x1000) / rowBytes - 1;
            strips = visH / rows;
            lastRows = visH - strips * rows;
            if (lastRows == 0) {
                strips--;
                lastRows = rows;
            }
            stripH = (float)rows * yScale * 4.0f;
            if (borg8->dat.format == BORG8_CI8) {
                fmt = G_IM_FMT_CI;
                gDPSetTextureLUT(g++, G_TT_RGBA16);
                gDPLoadTLUT_pal256(g++, borg8->dat.palette);
                gDPLoadSync(g++);
            } else {
                fmt = G_IM_FMT_I;
                if (borg8->dat.format == BORG8_IA8) fmt = G_IM_FMT_IA;
                gDPSetTextureLUT(g++, G_TT_NONE);
            }
            for (i = 0; i < strips; i++) {
                gDPLoadTextureTile(g++, bitmap, fmt, G_IM_SIZ_8b, width, 0,
                                   xOff, row, xOff + (visW - 1), row + rows, 0,
                                   G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                               (rows) << G_TEXTURE_IMAGE_FRAC);
                PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), top + stripH, dsdx, dtdy);
                top += stripH;
                row += rows;
            }
            stripH = (float)lastRows * yScale * 4.0f;
            gDPLoadTextureTile(g++, bitmap, fmt, G_IM_SIZ_8b, width, 0,
                               xOff, row, xOff + (visW - 1), row + (lastRows - 1), 0,
                               G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                           (lastRows - 1) << G_TEXTURE_IMAGE_FRAC);
            PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), PortRectEnd(top + stripH), dsdx, dtdy);
            break;
        }
        case BORG8_CI4:
        case BORG8_IA4:
        case BORG8_I4: {
            // pad the row to a 16-pixel (8-byte) boundary
            if (visW < 16) {
                pad = 16 - visW;
            } else if (visW & 15) {
                pad = 16 - (visW & 15);
            } else {
                pad = 0;
            }
            rowBytes = (visW + pad) >> 1;
            rows = ((borg8->dat.format == BORG8_CI4) ? 0x800 : 0x1000) / rowBytes - 1;
            strips = visH / rows;
            lastRows = visH - strips * rows;
            if (lastRows == 0) {
                strips--;
                lastRows = rows;
            }
            stripH = (float)rows * yScale * 4.0f;
            if (borg8->dat.format == BORG8_CI4) {
                fmt = G_IM_FMT_CI;
                gDPSetTextureLUT(g++, G_TT_RGBA16);
                // a CI4 palette has 16 colours
                gDPLoadTLUT_pal16(g++, 0, borg8->dat.palette);
                gDPLoadSync(g++);
            } else {
                fmt = G_IM_FMT_I;
                if (borg8->dat.format == BORG8_IA4) fmt = G_IM_FMT_IA;
                gDPSetTextureLUT(g++, G_TT_NONE);
            }
            for (i = 0; i < strips; i++) {
                gDPLoadTextureTile_4b(g++, bitmap, fmt, width, 0,
                                      xOff, row, xOff + (visW - 1), row + rows, 0,
                                      G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
                gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                               (rows) << G_TEXTURE_IMAGE_FRAC);
                PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), top + stripH, dsdx, dtdy);
                top += stripH;
                row += rows;
            }
            stripH = (float)lastRows * yScale * 4.0f;
            gDPLoadTextureTile_4b(g++, bitmap, fmt, width, 0,
                                  xOff, row, xOff + (visW - 1), row + (lastRows - 1), 0,
                                  G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (visW - 1) << G_TEXTURE_IMAGE_FRAC,
                           (lastRows - 1) << G_TEXTURE_IMAGE_FRAC);
            PORT_TEXRECT(g++, left, top, PortRectEnd(left + width4), PortRectEnd(top + stripH), dsdx, dtdy);
            break;
        }
        default:
            CRASH("N64BorgImage.cpp N64BorgImageDraw", "Image type was  not recognized.");
            break;
    }
    if (portFilter == PORT_2D_CRISP) gDPSetTextureFilter(g++, G_TF_BILERP);   // PORT (stage F)
#undef PORT_TEXRECT
    return g;
}

// Draw a whole image at (x, y), scaled and tinted (see N64BorgImageDraw).
Gfx* Borg8_DrawSimple(Gfx* g, Borg8Header* borg8, float x, float y, float xScale, float yScale, u8 red,
                      u8 green, u8 blue, u8 alpha) {
    return N64BorgImageDraw(g, borg8, x, y, 0, 0, borg8->dat.Width, borg8->dat.Height, xScale, yScale,
                            red, green, blue, alpha);
}

// Free an image.
void borg8_free(Borg8Header* header) {
    s32 memBefore = get_memUsed();
    if (header->head.index == -1) {
        HFREE(header, 591);
    } else {
        dec_borg_count(header->head.index);
    }
    borg_mem[8] -= memBefore - get_memUsed();
    borg_count[8]--;
}

// Draw a rectangle from (x, y) to (x1, y1) on the 320x240 screen in one colour.
Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha) {
    s16 left = x * sImageHScale;
    s16 top = y * sImageVScale;
    s16 right = (float)x1 * sImageHScale;
    s16 bottom = (float)y1 * sImageVScale;
    gDPPipeSync(gfx++);
    gDPSetPrimColor(gfx++, 0, 0, red, green, blue, alpha);
    gDPSetTextureLUT(gfx++, G_TT_NONE);
    // load the 8x8 texture (IA, 8 bits per texel) into texture memory
    gDPSetTextureImage(gfx++, G_IM_FMT_IA, G_IM_SIZ_8b, 8, fade_texture);
    gDPSetTile(gfx++, G_IM_FMT_IA, G_IM_SIZ_8b, 4, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
    gDPLoadSync(gfx++);
    gDPLoadTile(gfx++, G_TX_LOADTILE, 0, 0, 28 << 2, 28 << 2);  // (the ROM's values)
    gDPPipeSync(gfx++);
    gDPSetTile(gfx++, G_IM_FMT_IA, G_IM_SIZ_8b, 4, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
    gDPSetTileSize(gfx++, G_TX_RENDERTILE, 0, 0, 28 << 2, 28 << 2);
    // stretch the 8x8 texture over the rectangle
    s16 dsdx = (8.0f / (float)(right - left)) * 1024.0f;
    s16 dtdy = (8.0f / (float)(bottom - top)) * 1024.0f;
    // PORT (stage H2): a rectangle spanning the screen's width (fades, fills, the sky's rows) spans a wide window
    // (H5: or moves by the side scope's shift, port/picture.h: the combat health bars)
    float extra = (x == 0 && x1 >= SCREEN_WIDTH) ? Port_PictureWideExtra() * sImageHScale : 0.0f;
    float shift = extra > 0.0f ? 0.0f : Port_PictureSideShift() * sImageHScale;
    if (extra > 0.0f || shift != 0.0f) {
        s32 wl = (s32)((left - extra + shift) * 4.0f), wr = (s32)((right + extra + shift) * 4.0f);
        gSPWideTextureRectangle(gfx++, wl, top << 2, wr, bottom << 2, 0, 0, 0, dsdx, dtdy);
        return gfx;
    }
    gSPScisTextureRectangle(gfx++, left << 2, top << 2, right << 2, bottom << 2, 0, 0, 0, dsdx, dtdy);
    return gfx;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/borg_Image.inc"
