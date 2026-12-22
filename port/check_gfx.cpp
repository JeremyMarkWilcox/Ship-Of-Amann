// The check mode's graphics section (stage A5).
//   G1: the display-list walker (port/gfx_walk.h) on small constructed lists, one per kind of finding.
//   G3: the frame the port gives Fast3D (port/gfx_frame.h) around a game list.
//   G3a: the walker counts tile loads an unpatched Fast3D reads as block loads (cmake/patch-libultraship.cmake).
//   G4: the PNG writer and picture numbers (port/screenshot.h); the frame's copy to the last-frame buffer.
//   G5: the texture cache's ranges (port/tex_cache.h): merging, lookups, a game-heap free reported; the switch.
//   G6: what the game reads back (port/gfx_readback.h): getGfxLastFrame from a fake last frame; the depth default.
//       And (found in G6, the first fight) the combat radar blips: set up free, as their fields say.
//   F2: the sharp 2D copies (port/image2d.h): every format replicated k times, 4-bit widened, k from the scale, the
//       draw's blocks and edges against the vanilla draw's, the copies dropped with their source and when idle.
//   Upscaled: the 2D FILTER's UPSCALED (port/upscale.h, port/image2d.h): the filter on made-up pictures (flat, a
//       hard edge, a ramp, a grid), the option's three choices, the draw's copy and rectangle, what stays smooth.
//   HD: pictures redrawn at k times the size (borg8.h Borg8_PortScale): the converter's rules, the draw's rectangle
//       against an ordinary picture's (4:3 and wide), a part of one (a font's cell), the filter, an HD font sheet's
//       widths.

#include "check_gfx.h"
#include "check_report.h"

#include "typedefs.h"
#include "engine/graphics.h"
#include "port/gfx_walk.h"
#include "port/gfx_frame.h"
#include "port/screenshot.h"
#include "port/tex_cache.h"
#include "port/gfx_readback.h"
#include "port/image2d.h"
#include "port/upscale.h"
#include "port/picture.h"
#include "port/borg/converters.h"
#include "ui/font.h"
#include "borg/borg8.h"
#include "globals.h"
#include "combat/CombatGui.h"
#include "ui/widgets/BaseWidget.h"
#include "engine/heapN64.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "port/draw_distance.h"   // PORT (N1): the display list's size

using namespace CheckReport;

extern gfxManager gGfxManager;
extern u8 gCombatPortraitCount;           // src/combat/ui/Gui.cpp
extern CombatRadarBlip* gCombatRadarBlips;

namespace {

// Walk `list` alone (the stats start from nothing); `bufferBytes` 0: no buffer check.
const Port_GfxWalkStats& Walk(const Gfx* list, u32 listBytes = 0, u32 bufferBytes = 0) {
    Port_GfxWalkReset(false);
    Port_GfxWalk(list, listBytes, bufferBytes, "check");
    return Port_GfxWalkGetStats();
}

// Only the one kind of finding (once), nothing else.
bool Only(const Port_GfxWalkStats& s, Port_GfxFinding kind) {
    for (int k = 0; k < kGfxFindingKinds; k++)
        if (s.findings[k] != (k == kind ? 1u : 0u)) return false;
    return true;
}

void CheckWalker() {
    static Vtx vtx[4];
    static u16 texture[16];
    static Gfx child[2], top[8], bad[8], self[2];
    Gfx* g;

    // clean: a segment, a marked vertex load in it, a call to a list with a plain texture pointer
    g = child;
    gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, texture);
    gSPEndDisplayList(g++);
    g = top;
    gSPSegment(g++, 0xA, vtx);
    gSPVertex(g++, (Vtx*)(uintptr_t)0x0A000001, 4, 0);
    gSPDisplayList(g++, child);
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top, 5 * sizeof(Gfx), kPortGfxListCommands * sizeof(Gfx));
        u32 findings = Port_GfxWalkFindingCount();
        u32 commands = s.maxCommands;
        Check(findings == 0 && commands == 7, "a clean list: no findings (%u), 7 commands followed (%u)", findings,
              commands);
    }

    // a texture image in segment 0xB without bit 0 (what Anim.cpp's texture loads did before G2)
    g = bad;
    gDPSetTextureImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (void*)(uintptr_t)0x0B000000);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnmarked), "an unmarked segment address (0x0B000000) is found");

    // a call into a segment that was never set
    g = bad;
    gSPDisplayList(g++, (Gfx*)(uintptr_t)0x0D000001);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnresolved), "a list call into an unset segment is unresolved");

    // a segment base that is itself marked
    g = bad;
    gSPSegment(g++, 0x6, (void*)(uintptr_t)0x0A000001);
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxBadSegment), "a marked segment base is a bad segment");

    // a command outside F3DEX2 and the port's extensions
    g = bad;
    g->words.w0 = (uintptr_t)0x20u << 24;
    g->words.w1 = 0;
    g++;
    gSPEndDisplayList(g++);
    Check(Only(Walk(bad), kGfxUnknownOp), "an unknown command (0x20) is found");

    // a list longer than its buffer
    Check(Only(Walk(child, 0x200, 0x100), kGfxOverflow), "a list past its buffer is found");

    // a list that calls itself: F3DEX2's 18 levels, then too deep (once)
    g = self;
    gSPDisplayList(g++, self);
    gSPEndDisplayList(g++);
    Check(Only(Walk(self), kGfxTooDeep), "lists nested past 18 levels are found");

    // a list that branches to itself never ends
    g = self;
    gSPBranchList(g++, self);
    gSPEndDisplayList(g++);
    Check(Only(Walk(self), kGfxRunaway), "a list that never ends is stopped and found");

    // a branch doesn't come back: the branching list's next command isn't run
    g = top;
    gSPBranchList(g++, child);
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top);
        u32 commands = s.maxCommands;
        Check(Port_GfxWalkFindingCount() == 0 && commands == 3, "a branch doesn't return (3 commands, %u)", commands);
    }

    // counted for the log: a depth clear, another colour image, a texture invalidation
    static u16 depth[16], other[16];
    u16* savedDepth = gGfxManager.DepthBuffer;
    gGfxManager.DepthBuffer = depth;
    g = top;
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, depth);
    gDPSetColorImage(g++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 4, other);
    __gSPInvalidateTexCache(g++, (uintptr_t)texture);
    gSPEndDisplayList(g++);
    {
        const Port_GfxWalkStats& s = Walk(top);
        u32 clears = s.depthClears, others = s.otherColorImages, inval = s.invalidations;
        Check(Port_GfxWalkFindingCount() == 0 && clears == 1 && others == 1 && inval == 1,
              "counted: depth clears %u, other colour images %u, texture invalidations %u (1 each)", clears, others,
              inval);
    }
    gGfxManager.DepthBuffer = savedDepth;
    Port_GfxWalkReset();
}

// Tile loads from a 36-pixel-wide IA8 sheet, as the menu font's: a 4x9 glyph is 36 bytes, one row of the sheet.
u32 TilesAsBlocks(u32 width) {
    static u8 sheet[36 * 18];
    static Gfx list[16];
    Gfx* g = list;
    gDPLoadTextureTile(g++, sheet, G_IM_FMT_IA, G_IM_SIZ_8b, 36, 0, 12, 9, 12 + width - 1, 17, 0, G_TX_CLAMP,
                       G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPEndDisplayList(g++);
    Walk(list);
    return Port_GfxWalkFindingCount() == 0 ? Port_GfxWalkGetStats().tilesAsBlocks : 999;
}

// A one-row tile load from a `width`-pixel-wide 8-bit image as wide as the tile (as BORG8_Pixel's 1x1).
u32 OneRowTiles(u32 width) {
    static u8 pixel[16];
    static Gfx list[16];
    Gfx* g = list;
    gDPLoadTextureTile(g++, pixel, G_IM_FMT_IA, G_IM_SIZ_8b, width, 0, 0, 0, width - 1, 0, 0, G_TX_CLAMP, G_TX_CLAMP,
                       G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPEndDisplayList(g++);
    Walk(list);
    return Port_GfxWalkFindingCount() == 0 ? Port_GfxWalkGetStats().oneRowTiles : 999;
}

// Two strips loaded from the top left of a 320-pixel-wide 16-bit picture, as N64BorgImageDraw loads them for a
// picture 240 and then 320 pixels wide on screen (the pause menu's pages sliding in): 240x8 and 320x6 are as many
// bytes from the same address. `secondWidth`: the second strip's width (its height keeps the bytes the same).
u32 ShapeClashes(u32 secondWidth) {
    static u16 picture[320 * 16];
    static Gfx list[16];
    Gfx* g = list;
    gDPLoadTextureTile(g++, picture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 320, 0, 0, 0, 239, 7, 0, G_TX_CLAMP, G_TX_CLAMP,
                       G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    u32 secondHeight = 240 * 8 / secondWidth;
    gDPLoadTextureTile(g++, picture, G_IM_FMT_RGBA, G_IM_SIZ_16b, 320, 0, 0, 0, secondWidth - 1, secondHeight - 1, 0,
                       G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPEndDisplayList(g++);
    Walk(list);
    return Port_GfxWalkFindingCount() == 0 ? Port_GfxWalkGetStats().shapeClashes : 999;
}

void CheckTilesAsBlocks() {
    u32 narrow = TilesAsBlocks(4), wide = TilesAsBlocks(8);
    Check(narrow == 1, "a 4x9 tile of a 36-wide 8-bit image: counted as read as a block, no finding (%u)", narrow);
    Check(wide == 0, "an 8x9 tile of the same image: not counted (%u)", wide);
    u32 pixel = OneRowTiles(1), line = OneRowTiles(8);
    Check(pixel == 1, "a 1x1 8-bit image loaded as a tile (the game's box pixel): counted as read as empty (%u)", pixel);
    Check(line == 0, "an 8x1 one (a whole 8-byte line): not counted (%u)", line);
    u32 clash = ShapeClashes(320), same = ShapeClashes(240);
    Check(clash == 1, "a 320x6 strip where a 240x8 one was loaded (as many bytes): counted as mixed up by the cache (%u)",
          clash);
    Check(same == 0, "the 240x8 strip loaded again: not counted (%u)", same);
    Port_GfxWalkReset();
}

void CheckFrame() {
    static Gfx game[3];
    Gfx* g = game;
    gDPPipeSync(g++);
    gDPFullSync(g++);
    gSPEndDisplayList(g++);
    Gfx* frame = Port_GfxWrapFrame(game);
    u8 op0 = (u8)(frame[0].words.w0 >> 24), op1 = (u8)(frame[1].words.w0 >> 24);
    bool callsGame = op0 == G_DL && (Gfx*)frame[0].words.w1 == game && ((frame[0].words.w0 >> 16) & 0xFF) == G_DL_PUSH;
    Check(callsGame && op1 == G_ENDDL, "the frame calls the game's list (push), then ends (0x%02X 0x%02X)", op0, op1);
    const Port_GfxWalkStats& s = Walk(frame, sizeof(game), kPortGfxListCommands * sizeof(Gfx));
    u32 commands = s.maxCommands;
    Check(Port_GfxWalkFindingCount() == 0 && commands == 5, "the frame walks clean: the game's 3 commands and its 2 (%u)",
          commands);
    Port_GfxWalkReset();
}

// Read a PNG back as Port_WritePng writes it (stored deflate blocks), checking every chunk's CRC: the pixels, or
// empty if anything is wrong. Its own CRC, written from the PNG specification, so it checks the writer's.
std::vector<u8> ReadPng(const std::string& path, u32* w, u32* h) {
    std::vector<u8> f;
    if (FILE* in = fopen(path.c_str(), "rb")) {
        int c;
        while ((c = fgetc(in)) != EOF) f.push_back((u8)c);
        fclose(in);
    }
    auto be32 = [&](size_t i) { return (u32)f[i] << 24 | (u32)f[i + 1] << 16 | (u32)f[i + 2] << 8 | f[i + 3]; };
    auto crc = [](const u8* p, size_t n) {
        u32 c = 0xFFFFFFFF;
        for (size_t i = 0; i < n; i++) {
            c ^= p[i];
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
        }
        return ~c;
    };
    const u8 sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    if (f.size() < 8 || memcmp(f.data(), sig, 8) != 0) return {};
    std::vector<u8> z;
    for (size_t i = 8; i + 12 <= f.size();) {
        u32 len = be32(i);
        if (i + 12 + len > f.size() || crc(&f[i + 4], 4 + len) != be32(i + 8 + len)) return {};
        std::string type((const char*)&f[i + 4], 4);
        if (type == "IHDR") {
            *w = be32(i + 8);
            *h = be32(i + 12);
        } else if (type == "IDAT") {
            z.insert(z.end(), f.begin() + i + 8, f.begin() + i + 8 + len);
        }
        i += 12 + len;
    }
    std::vector<u8> raw;
    for (size_t i = 2; i + 5 <= z.size() - 4;) {   // stored blocks: final bit, LEN, NLEN, data
        u32 n = z[i + 1] | z[i + 2] << 8;
        if ((n ^ (z[i + 3] | z[i + 4] << 8)) != 0xFFFF) return {};
        raw.insert(raw.end(), z.begin() + i + 5, z.begin() + i + 5 + n);
        bool last = z[i] & 1;
        i += 5 + n;
        if (last) break;
    }
    std::vector<u8> rgb;
    for (u32 y = 0; y < *h; y++) {
        size_t row = (size_t)y * (*w * 3 + 1);
        if (row + *w * 3 + 1 > raw.size() || raw[row] != 0) return {};
        rgb.insert(rgb.end(), raw.begin() + row + 1, raw.begin() + row + 1 + *w * 3);
    }
    return rgb;
}

void CheckScreenshots(const std::string& dir) {
    // a 300x250 picture (more than one 64 KB deflate block): a gradient, its left quarter black
    const u32 w = 300, h = 250;
    std::vector<u8> rgb(w * h * 3);
    for (u32 y = 0; y < h; y++)
        for (u32 x = 0; x < w; x++) {
            u8* p = &rgb[(y * w + x) * 3];
            bool black = x < w / 4;
            p[0] = black ? 0 : (u8)x;
            p[1] = black ? 0 : (u8)y;
            p[2] = black ? 0 : 200;
        }
    std::string path = dir + "/check-screenshot.png";
    bool wrote = Port_WritePng(path, rgb.data(), w, h);
    u32 rw = 0, rh = 0;
    std::vector<u8> back = ReadPng(path, &rw, &rh);
    bool same = back == rgb;
    Check(wrote && rw == w && rh == h && same, "a 300x250 PNG written and read back: chunks' CRCs good, the same "
          "pixels (%ux%u, %s)", rw, rh, same ? "same" : "different");
    std::string last;
    Port_ImageStats first = Port_ImageStatsOf(rgb.data(), w, h, &last);
    float black = first.blackPercent, changed = first.changed;
    Check(black > 24.9f && black < 25.1f && changed < 0, "its numbers: black %.1f%% (25), the first shot (%.0f)",
          black, changed);
    Port_ImageStats again = Port_ImageStatsOf(rgb.data(), w, h, &last);
    for (u8& c : rgb) c = (u8)(255 - c);
    Port_ImageStats inverted = Port_ImageStatsOf(rgb.data(), w, h, &last);
    float same0 = again.changed, inv = inverted.changed;
    Check(same0 == 0.0f && inv > 50.0f, "changed from the last shot: the same picture 0 (%.1f), inverted a lot (%.1f)",
          same0, inv);
}

void CheckLastFrameCopy() {
    static Gfx game[2];
    Gfx* g = game;
    gDPPipeSync(g++);
    gSPEndDisplayList(g++);
    Port_GfxSetLastFrameBuffer(5);
    Gfx* frame = Port_GfxWrapFrame(game);
    u8 op1 = (u8)(frame[1].words.w0 >> 24), op2 = (u8)(frame[2].words.w0 >> 24);
    u32 dst = (u32)(frame[1].words.w0 >> 11) & 0x7FF, src = (u32)frame[1].words.w0 & 0x7FF;
    const Port_GfxWalkStats& s = Walk(frame);
    u32 findings = Port_GfxWalkFindingCount();
    Port_GfxSetLastFrameBuffer(-1);
    Check(op1 == G_COPYFB && dst == 5 && src == 0 && op2 == G_ENDDL && findings == 0,
          "with a last-frame buffer the frame copies the picture to it (G_COPYFB to %u from %u), then ends; it walks "
          "clean (%u findings)", dst, src, findings);
    (void)s;
    Port_GfxWalkReset();
}

void CheckTexCache() {
    // ranges queued out of order, two overlapping and one touching: merged into two
    Port_TexSetTaken(true);
    static u8 mem[0x400];
    Port_TexMemChanged(mem + 0x300, 0x40);
    Port_TexMemFreed(mem + 0x100, 0x80);
    Port_TexMemFreed(mem + 0x150, 0x80);   // overlaps the one before
    Port_TexMemChanged(mem + 0x1D0, 0x10); // starts where it ends
    std::vector<Port_TexRange> r = Port_TexTakeRanges();
    bool merged = r.size() == 2 && r[0].start == (uintptr_t)(mem + 0x100) && r[0].end == (uintptr_t)(mem + 0x1E0) &&
                  r[1].start == (uintptr_t)(mem + 0x300) && r[1].end == (uintptr_t)(mem + 0x340);
    u32 count = (u32)r.size();
    Check(merged, "four ranges queued (two overlapping, one touching): merged into two, sorted (%u)", count);
    bool inside = Port_TexInRanges(r, (uintptr_t)(mem + 0x100)) && Port_TexInRanges(r, (uintptr_t)(mem + 0x1DF)) &&
                  Port_TexInRanges(r, (uintptr_t)(mem + 0x33F));
    bool outside = !Port_TexInRanges(r, (uintptr_t)(mem + 0xFF)) && !Port_TexInRanges(r, (uintptr_t)(mem + 0x1E0)) &&
                   !Port_TexInRanges(r, (uintptr_t)(mem + 0x340)) && !Port_TexInRanges(r, (uintptr_t)mem);
    bool empty = Port_TexTakeRanges().empty();
    Check(inside && outside && empty, "lookups: first and last bytes in, the bytes around them out; the queue is "
          "empty after it was taken");
    // a game-heap block freed is reported with its memory
    u8* block = (u8*)HALLOC(0x200, 1);
    HFREE(block, 2);
    r = Port_TexTakeRanges();
    bool reported = r.size() == 1 && Port_TexInRanges(r, (uintptr_t)block) &&
                    Port_TexInRanges(r, (uintptr_t)(block + 0x1FF));
    Check(reported, "a game-heap block freed: its memory is queued (N64HeapFree)");
    Port_TexSetTaken(false);
    // the debug switch: the frame starts by dropping the whole cache
    static Gfx game[1];
    gSPEndDisplayList(&game[0]);
    Port_TexSetClearEveryFrame(true);
    Gfx* frame = Port_GfxWrapFrame(game);
    u8 op0 = (u8)(frame[0].words.w0 >> 24);
    uintptr_t addr = frame[0].words.w1;
    u8 op1 = (u8)(frame[1].words.w0 >> 24);
    Port_TexSetClearEveryFrame(false);
    Gfx* plain = Port_GfxWrapFrame(game);
    u8 plain0 = (u8)(plain[0].words.w0 >> 24);
    Check(op0 == G_INVALTEXCACHE && addr == 0 && op1 == G_DL && plain0 == G_DL,
          "with the switch on the frame starts with G_INVALTEXCACHE 0, then the game's list; off, the list at once");
}

// A fake last frame: each pixel's red is x / 10 and green y / 10 (both 0-31), blue 7, alpha 1.
u16 FakePixel(u32 x, u32 y) { return (u16)(((x / 10) & 31) << 11 | ((y / 10) & 31) << 6 | 7 << 1 | 1); }
int sFakeBuffer = -1;   // the buffer last asked for
bool FakeLastFrame(u16* out, u32 w, u32 h, int buffer) {
    sFakeBuffer = buffer;
    for (u32 y = 0; y < h; y++)
        for (u32 x = 0; x < w; x++) out[y * w + x] = FakePixel(x, y);
    return true;
}
u16 FakeDepth(float, float) { return 0x1234; }
int sFakeReads = 0;
bool CountedLastFrame(u16* out, u32 w, u32 h, int buffer) {
    sFakeReads++;
    return FakeLastFrame(out, w, h, buffer);
}

void CheckReadback() {
    u16 depthAlone = Port_GfxPixelDepth(10, 10);
    Check(depthAlone == 0xFFFC, "the depth without a program that draws: 0xFFFC, nothing in front (%04X)", depthAlone);
    Port_GfxReadbackNewFrame();
    Port_GfxSetReadback(FakeDepth, FakeLastFrame);
    u16 depth = Port_GfxPixelDepth(10, 10);
    gfxManager saved = gGfxManager;
    static u32 frameBuffer[320 * 240];
    gGfxManager.FrameBuffers[0] = frameBuffer;
    gGfxManager.bufferChoice = 0;
    gGfxManager.Hres[1] = 320;
    gGfxManager.Vres[1] = 240;
    bool right[2] = {};
    bool reported = false;
    for (int mode = 0; mode < 2; mode++) {
        gGfxManager.colordepth[1] = mode == 0 ? 16 : 32;
        u8 dest[4 * 3 * 2];
        Port_TexSetTaken(true);
        Graphics::passto_GetGfxLastFrame(dest, 4, 3, 16);   // 4x3 from 320x240: pixels (0, 80, 160, 240) x (0, 80, 160)
        std::vector<Port_TexRange> r = Port_TexTakeRanges();
        Port_TexSetTaken(false);
        reported = r.size() == 1 && Port_TexInRanges(r, (uintptr_t)dest) && Port_TexInRanges(r, (uintptr_t)(dest + 23));
        right[mode] = true;
        for (u32 j = 0; j < 3; j++)
            for (u32 i = 0; i < 4; i++) {
                u16 want = FakePixel(i * 80, j * 80);
                u16 got = (u16)(dest[(j * 4 + i) * 2] << 8 | dest[(j * 4 + i) * 2 + 1]);   // N64 order: big-endian
                if (got != want) right[mode] = false;
            }
    }
    // the game reads the frame buffer it draws next (bufferChoice): the frame from two frames back
    gGfxManager.FrameBuffers[1] = frameBuffer;
    gGfxManager.bufferChoice = 1;
    gGfxManager.colordepth[1] = 16;
    sFakeBuffer = -1;
    {
        u8 dest[4 * 3 * 2];
        Graphics::passto_GetGfxLastFrame(dest, 4, 3, 16);
    }
    int asked = sFakeBuffer;
    gGfxManager = saved;
    Port_GfxReadbackNewFrame();
    Port_GfxSetReadback(nullptr, nullptr);
    Check(asked == 1, "with the game about to draw into frame buffer 1, the copy of buffer 1 is read (%d)", asked);
    Check(depth == 0x1234, "the lens flare's depth comes from the program (%04X)", depth);
    Check(right[0] && right[1], "getGfxLastFrame: a 4x3 picture of the last frame, sampled at the right pixels, in N64 "
          "byte order, from a 16-bit (%s) and a 32-bit (%s) game screen", right[0] ? "right" : "wrong",
          right[1] ? "right" : "wrong");
    Check(reported, "the picture's memory is reported to the texture cache");

    // one read per drawn frame: the pause background and the save picture are read in the same retrace (G8)
    Port_GfxReadbackNewFrame();
    Port_GfxSetReadback(nullptr, CountedLastFrame);
    sFakeReads = 0;
    std::vector<u16> a(320 * 240), b(320 * 240);
    Port_GfxLastFrame(a.data(), 320, 240, 0);
    Port_GfxLastFrame(b.data(), 320, 240, 0);
    int sameFrame = sFakeReads;
    bool same = a == b && a[81 * 320 + 95] == FakePixel(95, 81);
    Port_GfxReadbackNewFrame();
    Port_GfxLastFrame(a.data(), 320, 240, 0);
    int afterNew = sFakeReads;
    Port_GfxReadbackNewFrame();
    Port_GfxSetReadback(nullptr, nullptr);
    Check(sameFrame == 1 && same, "the last frame is read once per drawn frame, the second read a copy (%d read(s))",
          sameFrame);
    Check(afterNew == 2, "a new frame is read again (%d reads)", afterNew);
}

// (B132) The frames of the world alone before a menu's picture, with frames Windows doesn't draw. The game's frames go
// to its two buffers in turn; `drawn` says which of them get drawn; a frame that isn't leaves its buffer's older one.
struct FrameRun {
    int buffer = 0;              // the one the game draws next
    int picture[2] = {-1, -1};   // the frame each buffer shows: the nth of the world alone, or -1 the HUD's
    void Build(bool world, bool drawn, int number) {
        if (world) Port_GfxWorldFrame();
        Port_GfxTaskBuilt(buffer);
        if (drawn) {
            picture[buffer] = number;
            Port_GfxBufferDrawn(buffer);
        }
        buffer ^= 1;
    }
    int Read() {   // the picture the game gets when it asks for the buffer it draws next
        u16 px[4];
        Port_GfxReadbackNewFrame();
        Port_GfxLastFrame(px, 2, 2, buffer);
        return picture[sFakeBuffer];
    }
    // a menu opens: the frames of the world alone, as the map and the battle draw them, then the picture
    int Menu(const std::function<bool(int)>& drawn, int* waited) {
        int n = 0;
        while (n < 2 || (!Port_GfxWorldFrameDrawn(n) && n < kPortWorldFramesMax)) {
            n++;
            Build(true, drawn(n), n);
        }
        *waited = n;
        return Read();
    }
};
void CheckWorldFrames() {
    Port_GfxSetReadback(nullptr, FakeLastFrame);
    auto run = [](const std::function<bool(int)>& drawn, int* waited) {
        Port_GfxWorldResetForCheck();
        FrameRun r;
        for (int i = 0; i < 10; i++) r.Build(false, true, -1);   // walking, the HUD on
        return r.Menu(drawn, waited);
    };
    int wAll, wEven, wOdd, wRow, wNone;
    int all = run([](int) { return true; }, &wAll), even = run([](int n) { return n % 2 == 0; }, &wEven),
        odd = run([](int n) { return n % 2 == 1; }, &wOdd), row = run([](int n) { return n > 5; }, &wRow),
        none = run([](int) { return false; }, &wNone);
    Check(wAll == 2 && all == 1 && wEven == 2 && even == 2 && wOdd == 2 && odd == 1 && wRow == 6 && row == 6,
          "a menu's picture is of the world alone (B132): every frame drawn, the %dst of %d; only every other one drawn, the "
          "%dnd of %d or the %dst of %d; the first five skipped, the %dth of %d", all, wAll, even, wEven, odd, wOdd, row, wRow);
    Check(wNone == kPortWorldFramesMax && none == -1,
          "with no frame drawn at all the menu still opens, after %d frames (%d: the last picture there was)", wNone, none);
    // an ordinary picture a second later (an autosave's), only every other frame drawn since: the buffer asked for, with
    // the HUD; the other one still has the menu's old frame of the world alone, which isn't taken for a new one
    Port_GfxWorldResetForCheck();
    FrameRun r;
    int waited;
    r.Menu([](int n) { return n % 2 == 0; }, &waited);
    for (int i = 0; i < 60; i++) r.Build(false, i % 2 == 0, -1);
    int asked = r.buffer, later = r.Read(), read = sFakeBuffer, old = r.picture[asked ^ 1];
    r.Build(false, true, -2);   // one more, and the game asks for the buffer that has the old one
    int asked2 = r.buffer, later2 = r.Read(), read2 = sFakeBuffer;
    Port_GfxWorldResetForCheck();
    Port_GfxReadbackNewFrame();
    Port_GfxSetReadback(nullptr, nullptr);
    Check(read == asked && later == -1 && old == 2 && read2 == (asked2 ^ 1) && later2 == -2 && Port_GfxWorldFrameDrawn(2),
          "a picture a second after a menu's is read from the buffer asked for (%d, asked %d: %d), not the menu's old one "
          "(%d); asked for the buffer that has only that old one, the other is read (%d, asked %d: %d); without a program "
          "that draws no frame is waited for", read, asked, later, old, read2, asked2, later2);
}

// draw_radar_blip marks a blip free (it wrote word 3 of the blip, isFree only in the N64 layout), and
// get_combat_gui_index_ finds it: before the fix none was free and the first fight crashed.
// (0x1C6: BORG8_RADAR_BLIP_BIG; it and the two globals are src/combat/ui/Gui.cpp's own)
void CheckRadarBlips() {
    CombatRadarBlip blips[2];
    memset(blips, 0, sizeof(blips));
    CombatRadarBlip* savedBlips = gCombatRadarBlips;
    u8 savedCount = gCombatPortraitCount;
    gCombatRadarBlips = blips;
    gCombatPortraitCount = 2;
    draw_radar_blip(0, NULL, 270, 40, 2, 0x1C6, 23, 23, 0, 2, 1);   // a party blip, as combat_gui_init_2
    draw_radar_blip(1, NULL, 21, 40, 2, 0x1C6, 23, 23, 1, 0, 1);    // an enemy blip
    int isFree = blips[0].isFree, forSummon = blips[0].forSummon;
    u32 side0 = blips[0].side, side1 = blips[1].side;
    s16 w = blips[0].width, h = blips[0].height;
    u8 party = get_combat_gui_index_(0), enemy = get_combat_gui_index_(1);
    for (CombatRadarBlip& b : blips) delete b.widget;
    gCombatRadarBlips = savedBlips;
    gCombatPortraitCount = savedCount;
    Check(isFree == 1 && forSummon == 0 && w == 23 && h == 23 && side0 == 0 && side1 == 1,
          "a radar blip set up: free %d, for a summon %d, %dx%d, sides %u and %u", isFree, forSummon, w, h, side0, side1);
    Check(party == 0 && enemy == 1, "the first free blip of each side is found (party %u, enemies %u)", party, enemy);
}

// The fill colour of the game's rectangles (SomeOtherInit, DebugDrawRect: the screen borders, the fades). Fast3D
// reads it as RGBA5551, so it is packed that way for the 32-bit screen too; before G7 black came out blue there.
u32 FillColourOf(const Gfx* list, int count) {
    for (int i = 0; i < count; i++)
        if ((u8)(list[i].words.w0 >> 24) == (u8)G_SETFILLCOLOR) return (u32)list[i].words.w1;
    return 0xDEADBEEF;
}

void CheckVideoModes() {
    gfxManager saved = gGfxManager;
    const u8 colours[3][4] = {{0, 0, 0, 255}, {255, 255, 255, 255}, {200, 40, 90, 255}};
    bool right[2] = {true, true};
    u32 got32 = 0;
    for (int mode = 0; mode < 2; mode++) {
        gGfxManager.Hres[1] = 320;
        gGfxManager.Vres[1] = 240;
        gGfxManager.colordepth[1] = mode == 0 ? 16 : 32;
        for (const auto& c : colours) {
            u32 want = (u32)GPACK_RGBA5551(c[0], c[1], c[2], c[3]) << 16 | GPACK_RGBA5551(c[0], c[1], c[2], c[3]);
            Gfx list[8];
            Gfx* end = Graphics::SomeOtherInit(list, 0, 0, 320, 240, c[0], c[1], c[2], c[3]);
            u32 a = FillColourOf(list, (int)(end - list));
            end = Graphics::DebugDrawRect(list, 0, 0, 320, 240, c[0], c[1], c[2], c[3]);
            u32 b = FillColourOf(list, (int)(end - list));
            if (a != want || b != want) right[mode] = false;
            if (mode == 1 && c == colours[0]) got32 = a;
        }
    }
    // the three modes of the options menu (res_colormode) are accepted with the Expansion Pak (8 MB on PC)
    gGfxManager.ram_size = 0x800000;
    bool accepted = true;
    for (int i = 0; i < 3; i++) {
        Graphics::SetGfxMode(res_colormode[i].Hres, res_colormode[i].Vres, res_colormode[i].colorDepth);
        if (gGfxManager.Hres[0] != res_colormode[i].Hres || gGfxManager.colordepth[0] != res_colormode[i].colorDepth)
            accepted = false;
    }
    gGfxManager = saved;
    Check(right[0], "fill colours on the 16-bit screen are RGBA5551, both halves");
    Check(right[1], "fill colours on the 32-bit screen are RGBA5551 too, as Fast3D reads them (black: %08X)", got32);
    Check(accepted, "Normal Resolution, High Resolution and 32 Bit Color are accepted modes (320x240 16-bit, 512x240 "
          "16-bit, 320x240 32-bit)");
}

} // namespace

// ---- F2: the sharp 2D copies ----

extern float sImageHScale, sImageVScale;   // src/borg/Image.cpp

namespace {

// A 6x4 picture of `format` whose texel (x, y) is made from its position (in N64 byte order); the palette for CI.
struct TestImage {
    Borg8Header header;
    u8 pixels[6 * 4 * 4];
    u16 palette[256];
    TestImage(u16 format) {
        memset(this, 0, sizeof *this);
        header.head.index = -1;
        header.dat.format = format;
        header.dat.Width = 6;
        header.dat.Height = 4;
        header.dat.offset = pixels;
        header.dat.palette = (format == BORG8_CI8 || format == BORG8_CI4) ? palette : nullptr;
        for (int i = 0; i < 256; i++) palette[i] = (u16)(0x1234 + i * 7);
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 6; x++) {
                u32 v = (u32)(x + y * 6);   // 0-23
                switch (format) {
                    case BORG8_RBGA32: for (int b = 0; b < 4; b++) pixels[(y * 6 + x) * 4 + b] = (u8)(v * 10 + b); break;
                    case BORG8_RGBA16: case BORG8_IA16:
                        pixels[(y * 6 + x) * 2] = (u8)(v * 9);
                        pixels[(y * 6 + x) * 2 + 1] = (u8)(v * 9 + 1);
                        break;
                    case BORG8_CI8: case BORG8_IA8: case BORG8_I8: pixels[y * 6 + x] = (u8)(v * 10); break;
                    default: {   // 4-bit: rows of 3 bytes, the first texel in the high nibble
                        u8 n = (u8)(v & 15);
                        pixels[y * 3 + x / 2] |= (x & 1) ? n : (n << 4);
                    }
                }
            }
    }
    // The copy's bytes for source texel (x, y), as the widening rule says.
    void Expected(int x, int y, u8* out, int* bytes) const {
        u32 v = (u32)(x + y * 6);
        u8 n = (u8)(v & 15);
        switch (header.dat.format) {
            case BORG8_RBGA32: *bytes = 4; for (int b = 0; b < 4; b++) out[b] = (u8)(v * 10 + b); break;
            case BORG8_RGBA16: case BORG8_IA16: *bytes = 2; out[0] = (u8)(v * 9); out[1] = (u8)(v * 9 + 1); break;
            case BORG8_CI8: case BORG8_IA8: case BORG8_I8: *bytes = 1; out[0] = (u8)(v * 10); break;
            case BORG8_CI4: *bytes = 1; out[0] = n; break;
            case BORG8_I4: *bytes = 1; out[0] = (u8)(n * 0x11); break;
            case BORG8_IA4: *bytes = 2; out[0] = (u8)((n >> 1) * 0x24); out[1] = (n & 1) ? 0xFF : 0; break;
        }
    }
};

// The rectangles of a list: how many, the outer edges (10.2), the first one's dsdx/dtdy.
struct Rects {
    int count = 0;
    s32 minX = 1 << 30, minY = 1 << 30, maxX = -1, maxY = -1;
    u32 dsdx = 0, dtdy = 0;
};
Rects ScanRects(const Gfx* g, const Gfx* end) {
    Rects r;
    for (; g < end; g++) {
        u32 w0 = (u32)g->words.w0;
        if ((w0 >> 24) != G_TEXRECT) continue;
        u32 w1 = (u32)g->words.w1;
        s32 xh = (w0 >> 12) & 0xFFF, yh = w0 & 0xFFF, xl = (w1 >> 12) & 0xFFF, yl = w1 & 0xFFF;
        if (xl < r.minX) r.minX = xl;
        if (yl < r.minY) r.minY = yl;
        if (xh > r.maxX) r.maxX = xh;
        if (yh > r.maxY) r.maxY = yh;
        if (r.count == 0) {
            u32 half2 = (u32)g[2].words.w1;
            r.dsdx = half2 >> 16;
            r.dtdy = half2 & 0xFFFF;
        }
        r.count++;
    }
    return r;
}

void CheckSharpCopies() {
    const u16 formats[] = {BORG8_RBGA32, BORG8_RGBA16, BORG8_IA16, BORG8_CI8, BORG8_IA8, BORG8_I8,
                           BORG8_CI4, BORG8_IA4, BORG8_I4};
    const char* names[] = {"RGBA32", "RGBA16", "IA16", "CI8", "IA8", "I8", "CI4", "IA4", "I4"};
    Port_Image2DDropCopies();
    // every format: a 3x2 copy of a 6x4 picture has every texel's bytes repeated 3 across and 2 down
    for (int f = 0; f < 9; f++) {
        TestImage img(formats[f]);
        const Port_Image2DCopy* c = Port_Image2DGetCopy(&img.header, 3, 2);
        bool ok = c && c->width == 18 && c->height == 8 && c->kx == 3 && c->ky == 2;
        int bytes = 0;
        u8 want[4];
        if (ok) {
            int cb = c->siz == G_IM_SIZ_32b ? 4 : c->siz == G_IM_SIZ_16b ? 2 : 1;
            for (int y = 0; y < 8 && ok; y++)
                for (int x = 0; x < 18 && ok; x++) {
                    img.Expected(x / 3, y / 2, want, &bytes);
                    ok = bytes == cb && memcmp(c->pixels + ((size_t)y * 18 + x) * cb, want, cb) == 0;
                }
        }
        if (ok && formats[f] == BORG8_CI4) {
            ok = c->fmt == G_IM_FMT_CI && c->siz == G_IM_SIZ_8b && c->palette != img.palette &&
                 memcmp(c->palette, img.palette, 32) == 0 && c->palette[16] == 0 && c->palette[255] == 0;
        }
        if (ok && formats[f] == BORG8_CI8) ok = c->fmt == G_IM_FMT_CI && c->palette == img.palette;
        if (ok && formats[f] == BORG8_IA4) ok = c->fmt == G_IM_FMT_IA && c->siz == G_IM_SIZ_16b;
        if (ok && formats[f] == BORG8_I4) ok = c->fmt == G_IM_FMT_I && c->siz == G_IM_SIZ_8b;
        Check(ok, "%s: a 3x2 copy of a 6x4 picture: 18x8, every texel repeated, the format %s", names[f],
              formats[f] == BORG8_CI4 ? "CI8 with the 16 colours in a 256-colour palette"
              : formats[f] == BORG8_IA4 ? "IA16 (intensity x 36, alpha 0 or 255)"
              : formats[f] == BORG8_I4 ? "I8 (x 17)" : "kept");
        Port_Image2DDropCopies();
    }
    Port_Image2DSharpStats st = Port_Image2DSharpGetStats();
    Check(st.copies == 0 && st.made >= 9 && st.dropped >= 9, "the copies are dropped: 0 kept (%u), %u made, %u dropped",
          st.copies, st.made, st.dropped);
    // the draw: a 320x240 CI8 picture at scale 1 with the frame 4.5 times the screen -> k 5, a 1600x1200 copy, drawn
    // as 2x2 blocks of at most 1016 texels; its outer edges are the vanilla draw's; dsdx is 1024 x 5 / 1
    float fx, fy;
    Port_Image2DGetFrameScale(&fx, &fy);
    Port_Image2DSetFrameScale(4.5f, 4.5f);
    float hs = sImageHScale, vs = sImageVScale;
    sImageHScale = sImageVScale = 1.0f;
    static Borg8Header big;
    u8* bigPixels = (u8*)HALLOC(320 * 240, 1);   // in the game heap, as a real picture is (the walker knows the heap)
    u16* bigPal = (u16*)HALLOC(512, 1);
    memset(bigPixels, 0, 320 * 240);
    memset(bigPal, 0, 512);
    memset(&big, 0, sizeof big);
    big.head.index = -1;
    big.dat.format = BORG8_CI8;
    big.dat.Width = 320;
    big.dat.Height = 240;
    big.dat.offset = bigPixels;
    big.dat.palette = bigPal;
    static Gfx sharpList[400], vanillaList[1200];   // (vanilla: 48 strips of 11 commands)
    Gfx* end = Port_Image2DDrawSharp(sharpList, &big, 10.25f, 5.5f, 3, 1, 320, 240, 1.0f, 1.0f, 255, 255, 255, 255);
    Rects sr = end ? ScanRects(sharpList, end) : Rects();
    u32 findings = 99;
    if (end) {
        gSPEndDisplayList(end);   // (the draw ends no list; the walker needs an end)
        Walk(sharpList, (u32)((end + 1 - sharpList) * sizeof(Gfx)));
        findings = Port_GfxWalkFindingCount();
    }
    Check(end && sr.count == 4 && findings == 0, "a 320x240 CI8 picture at 4.5x: drawn from a 5x copy as 4 blocks (%d), "
          "the list walks clean (%u findings)", sr.count, findings);
    Gfx* vend = N64BorgImageDraw(vanillaList, &big, 10.25f, 5.5f, 3, 1, 320, 240, 1.0f, 1.0f, 255, 255, 255, 255);
    Rects vr = ScanRects(vanillaList, vend);
    bool edges = sr.minX == vr.minX && sr.minY == vr.minY && sr.maxX == vr.maxX && sr.maxY == vr.maxY;
    Check(edges && vr.count > 1 && sr.dsdx == 5120 && sr.dtdy == 5120,
          "its outer edges are the vanilla draw's (%d,%d-%d,%d vs %d,%d-%d,%d; vanilla %d strips); dsdx %u dtdy %u (5120)",
          sr.minX, sr.minY, sr.maxX, sr.maxY, vr.minX, vr.minY, vr.maxX, vr.maxY, vr.count, sr.dsdx, sr.dtdy);
    // k: rounded (4.5 x 0.3 = 1.35 -> 1 on both axes: the vanilla path draws it), capped at 8 (frame 9: 9 -> 8),
    // and kept inside the image command's width (a 1000-wide picture at 6x: 4)
    bool fallback = Port_Image2DDrawSharp(sharpList, &big, 0, 0, 0, 0, 320, 240, 0.3f, 0.3f, 255, 255, 255, 255) == nullptr;
    Port_Image2DSetFrameScale(9.0f, 9.0f);
    end = Port_Image2DDrawSharp(sharpList, &big, 0, 0, 0, 0, 320, 240, 1.0f, 1.0f, 255, 255, 255, 255);
    Rects r9 = end ? ScanRects(sharpList, end) : Rects();
    static Borg8Header wide;
    static u8 widePixels[1000 * 2];
    wide = big;
    wide.dat.format = BORG8_I8;
    wide.dat.palette = nullptr;
    wide.dat.Width = 1000;
    wide.dat.Height = 2;
    wide.dat.offset = widePixels;
    Port_Image2DSetFrameScale(6.0f, 6.0f);
    end = Port_Image2DDrawSharp(sharpList, &wide, 0, 0, 0, 0, 1000, 2, 1.0f, 1.0f, 255, 255, 255, 255);
    Rects rw = end ? ScanRects(sharpList, end) : Rects();
    Check(fallback && r9.dsdx == 8192 && rw.dsdx == 4096 && rw.dtdy == 6144,
          "k: 1.35 -> the vanilla path (%s); 9 -> 8 (dsdx %u, 8192); a 1000-wide picture at 6x -> 4 across, 6 down (%u, %u)",
          fallback ? "yes" : "no", r9.dsdx, rw.dsdx, rw.dtdy);
    // the hooks: the source rewritten in place drops its copies, and the texture cache is told the copies' memory
    Port_TexSetTaken(true);
    Port_TexTakeRanges();
    const Port_Image2DCopy* kept = Port_Image2DGetCopy(&big, 5, 5);
    const u8* copyPixels = kept ? kept->pixels : nullptr;
    st = Port_Image2DSharpGetStats();
    u32 before = st.copies;
    Port_TexMemChanged(bigPixels + 100, 1);
    st = Port_Image2DSharpGetStats();
    std::vector<Port_TexRange> ranges = Port_TexTakeRanges();
    bool told = copyPixels && Port_TexInRanges(ranges, (uintptr_t)copyPixels) &&
                Port_TexInRanges(ranges, (uintptr_t)copyPixels + 1600 * 1200 - 1);
    Check(before >= 1 && st.copies == before - 2 && told,
          "the source changed in place: its two copies (5x and 8x) dropped (%u -> %u), the texture cache told their "
          "memory (%s)", before, st.copies, told ? "yes" : "no");
    // idle: a copy unused for 600 retraces is dropped
    Port_Image2DDropCopies();
    kept = Port_Image2DGetCopy(&big, 2, 2);
    for (int i = 0; i < 600; i++) Port_Image2DRetrace();
    u32 still = Port_Image2DSharpGetStats().copies;
    Port_Image2DRetrace();
    u32 after = Port_Image2DSharpGetStats().copies;
    Check(kept && still >= 1 && after == still - 1, "a copy unused for 600 retraces is dropped at the 601st (%u -> %u)",
          still, after);
    Port_Image2DDropCopies();
    HFREE(bigPixels, 3);
    HFREE(bigPal, 3);
    Port_TexTakeRanges();
    Port_TexSetTaken(false);
    Port_Image2DSetFrameScale(fx, fy);
    sImageHScale = hs;
    sImageVScale = vs;
}

// ---- HD pictures ----

// (U75, B105) the step that fills a rectangle's span (10.2) with a part's texels
static u32 fillStep(int texels, int a0, int a1) {
    return (u32)((float)texels * 4096.0f / (float)(a1 - a0) + 0.5f);
}

// The rectangles of a list, ordinary and wide: how many, the outer edges (10.2), the first one's dsdx/dtdy.
Rects ScanAnyRects(const Gfx* g, const Gfx* end) {
    Rects r;
    for (; g < end; g++) {
        u32 w0 = (u32)g->words.w0, w1 = (u32)g->words.w1;
        s32 xh, yh, xl, yl;
        if ((w0 >> 24) == G_TEXRECT) {
            xh = (w0 >> 12) & 0xFFF, yh = w0 & 0xFFF, xl = (w1 >> 12) & 0xFFF, yl = w1 & 0xFFF;
        } else if ((w0 >> 24) == G_TEXRECT_WIDE) {
            auto s24 = [](u32 v) { return (s32)(v << 8) >> 8; };
            xh = s24(w0 & 0xFFFFFF), yh = s24(w1 & 0xFFFFFF);
            xl = s24((u32)g[1].words.w0 & 0xFFFFFF), yl = s24((u32)g[1].words.w1 & 0xFFFFFF);
        } else {
            continue;
        }
        if (xl < r.minX) r.minX = xl;
        if (yl < r.minY) r.minY = yl;
        if (xh > r.maxX) r.maxX = xh;
        if (yh > r.maxY) r.maxY = yh;
        if (r.count == 0) {
            u32 half2 = (u32)g[2].words.w1;
            r.dsdx = half2 >> 16;
            r.dtdy = half2 & 0xFFFF;
        }
        r.count++;
        g += 2;
    }
    return r;
}
bool SameEdges(const Rects& a, const Rects& b) {
    return a.count > 0 && b.count > 0 && a.minX == b.minX && a.minY == b.minY && a.maxX == b.maxX && a.maxY == b.maxY;
}
int CountFilterCommands(const Gfx* g, const Gfx* end) {   // gDPSetTextureFilter(G_TF_POINT) commands
    Gfx point[1];
    Gfx* p = point;
    gDPSetTextureFilter(p++, G_TF_POINT);
    int n = 0;
    for (; g < end; g++)
        if ((u32)g->words.w0 == (u32)point[0].words.w0 && (u32)g->words.w1 == (u32)point[0].words.w1) n++;
    return n;
}

// A picture in the game heap (as a loaded one is): `w` x `h` of the original's pixels, k times that in memory.
struct HeapPicture {
    Borg8Header header;
    u8* pixels;
    size_t bytes;
    HeapPicture(u16 format, u16 w, u16 h, u16 k) {
        int bpp = format == BORG8_RBGA32 ? 4 : (format == BORG8_RGBA16 || format == BORG8_IA16) ? 2 : 1;
        int scale = k >= 2 ? k : 1;
        bytes = (size_t)w * scale * h * scale * bpp;
        pixels = (u8*)HALLOC(bytes, 1);
        memset(pixels, 0, bytes);
        memset(&header, 0, sizeof header);
        header.head.index = -1;
        header.dat.format = format;
        header.dat.Width = w;
        header.dat.Height = h;
        header.dat.unk06 = k;
        header.dat.offset = pixels;
    }
    ~HeapPicture() { HFREE(pixels, 2); }
};

void CheckHDPictures() {
    // the converter: the factor at 0x06 sizes the pixels; 4-bit, too big a factor and too wide a picture are refused
    {
        auto file = [](u16 format, u16 w, u16 h, u16 k, size_t pixelBytes) {
            std::vector<u8> f(16 + pixelBytes, 0);
            f[0] = (u8)(format >> 8), f[1] = (u8)format, f[2] = (u8)(w >> 8), f[3] = (u8)w, f[4] = (u8)(h >> 8), f[5] = (u8)h;
            f[6] = (u8)(k >> 8), f[7] = (u8)k;
            f[11] = 16, f[15] = 16;
            return f;
        };
        char why[160];
        auto size = [&](const std::vector<u8>& f) { why[0] = 0; return kBorg8Converter.pcSize(f.data(), f.size(), why, sizeof why); };
        std::vector<u8> good = file(BORG8_IA8, 8, 4, 4, 32 * 16), plain = file(BORG8_IA8, 8, 4, 0, 32), one = file(BORG8_IA8, 8, 4, 1, 32);
        size_t goodSize = size(good), plainSize = size(plain), oneSize = size(one);
        bool converted = false;
        if (goodSize) {
            std::vector<u8> out(goodSize);
            good[16 + 32 * 16 - 1] = 0x5A;
            converted = kBorg8Converter.convert(out.data(), out.size(), good.data(), good.size(), why, sizeof why);
            const Borg8Data* d = (const Borg8Data*)out.data();
            converted = converted && d->Width == 8 && d->Height == 4 && d->unk06 == 4 && Borg8_PortScale(d) == 4 &&
                        out.back() == 0x5A;
        }
        bool shortRefused = size(file(BORG8_IA8, 8, 4, 4, 32 * 16 - 1)) == 0;
        bool fourBit = size(file(BORG8_I4, 16, 4, 2, 16 * 2 * 4 * 2)) == 0;
        bool factor9 = size(file(BORG8_IA8, 8, 4, 9, 72 * 36)) == 0;
        bool tooWide = size(file(BORG8_IA8, 2000, 1, 4, 8000 * 4)) == 0;
        Check(goodSize == sizeof(Borg8Data) + 512 && plainSize == sizeof(Borg8Data) + 32 && oneSize == plainSize &&
              converted && shortRefused && fourBit && factor9 && tooWide,
              "HD pictures, the converter: an 8x4 IA8 picture with factor 4 is 32x16 pixels and keeps its 8x4 size "
              "(%s); factors 0 and 1 are ordinary; refused: a byte short (%s), a 4-bit format (%s), factor 9 (%s), "
              "8000 pixels wide (%s)", converted ? "yes" : "no", shortRefused ? "yes" : "no", fourBit ? "yes" : "no",
              factor9 ? "yes" : "no", tooWide ? "yes" : "no");
    }
    float hs = sImageHScale, vs = sImageVScale;
    sImageHScale = sImageVScale = 1.0f;
    Port_PictureShape shape0 = Port_PictureGetSetting();
    Port_PictureSetSetting(PORT_PICTURE_4_3);
    static Gfx hdList[400], plainList[4000];   // (an ordinary RGBA32 page: 120 strips of 11 commands)
    u32 draws0 = Port_Image2DHDDrawCount();
    // the whole picture: one rectangle where the original's strips would be, k texels to a pixel; (U75, B105) the
    // far edges rounded up to whole pixels, the texels stretched to fill them (no smeared last column)
    {
        HeapPicture hd(BORG8_IA8, 42, 17, 4), plain(BORG8_IA8, 42, 17, 0);
        Gfx* end = N64BorgImageDraw(hdList, &hd.header, 100.25f, 50.5f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        Gfx* pend = N64BorgImageDraw(plainList, &plain.header, 100.25f, 50.5f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        Rects a = ScanAnyRects(hdList, end), b = ScanAnyRects(plainList, pend);
        gSPEndDisplayList(end);
        Walk(hdList, (u32)((end + 1 - hdList) * sizeof(Gfx)));
        u32 findings = Port_GfxWalkFindingCount();
        Check(a.count == 1 && SameEdges(a, b) && a.dsdx == fillStep(168, a.minX, a.maxX) &&
                  a.dtdy == fillStep(68, a.minY, a.maxY) && a.dsdx < 4096 && b.dsdx == 1024 && findings == 0,
              "HD pictures: a 42x17 picture at factor 4 (168x68 pixels) is one rectangle with the ordinary picture's "
              "edges (%d,%d-%d,%d vs %d,%d-%d,%d), its texels filling them (dsdx %u, dtdy %u: 4 a pixel, a little less "
              "as it starts part-way into a pixel); the list walks clean (%u)",
              a.minX, a.minY, a.maxX, a.maxY, b.minX, b.minY, b.maxX, b.maxY, a.dsdx, a.dtdy, findings);
        // scaled, as a widget stretches a picture
        end = N64BorgImageDraw(hdList, &hd.header, 10.0f, 20.0f, 0, 0, 42, 17, 2.0f, 1.5f, 255, 255, 255, 255);
        pend = N64BorgImageDraw(plainList, &plain.header, 10.0f, 20.0f, 0, 0, 42, 17, 2.0f, 1.5f, 255, 255, 255, 255);
        a = ScanAnyRects(hdList, end), b = ScanAnyRects(plainList, pend);
        Check(SameEdges(a, b) && a.dsdx == 2048 && a.dtdy == fillStep(68, a.minY, a.maxY), "HD pictures: stretched 2 by 1.5 it fills the same "
              "rectangle (%d,%d-%d,%d vs %d,%d-%d,%d; dsdx %u, dtdy %u)", a.minX, a.minY, a.maxX, a.maxY, b.minX,
              b.minY, b.maxX, b.maxY, a.dsdx, a.dtdy);
    }
    // a part of one (a font's cell, the third column and second row of a 36x18 sheet of 12x9 cells), from its texels
    {
        HeapPicture hd(BORG8_IA8, 36, 18, 4), plain(BORG8_IA8, 36, 18, 0);
        Gfx* end = N64BorgImageDraw(hdList, &hd.header, 30.0f, 40.0f, 24, 9, 31, 18, 1.0f, 1.0f, 255, 255, 255, 255);
        Gfx* pend = N64BorgImageDraw(plainList, &plain.header, 30.0f, 40.0f, 24, 9, 31, 18, 1.0f, 1.0f, 255, 255, 255, 255);
        Rects a = ScanAnyRects(hdList, end), b = ScanAnyRects(plainList, pend);
        // the load starts at the cell's first texel: row 9 x 4, column 24 x 4 (on an 8-texel boundary), 144 a row
        const u8* want = hd.pixels + (size_t)36 * 144 + 96;
        bool from = false;
        for (const Gfx* g = hdList; g < end; g++)
            if (((u32)g->words.w0 >> 24) == G_SETTIMG) from = (const u8*)g->words.w1 == want;
        Check(SameEdges(a, b) && a.count == 1 && from, "HD pictures: a part (24,9)-(31,18) fills the ordinary part's "
              "rectangle (%d,%d-%d,%d vs %d,%d-%d,%d) from the picture's texel (96, 36) (%s)", a.minX, a.minY, a.maxX,
              a.maxY, b.minX, b.minY, b.maxX, b.maxY, from ? "yes" : "no");
    }
    // a full page in full colour: 1280x960, loaded in blocks of at most 1016 texels
    {
        HeapPicture hd(BORG8_RBGA32, 320, 240, 4), plain(BORG8_RBGA32, 320, 240, 0);
        Gfx* end = N64BorgImageDraw(hdList, &hd.header, 0, 0, 0, 0, 320, 240, 1.0f, 1.0f, 255, 255, 255, 255);
        Gfx* pend = N64BorgImageDraw(plainList, &plain.header, 0, 0, 0, 0, 320, 240, 1.0f, 1.0f, 255, 255, 255, 255);
        Rects a = ScanAnyRects(hdList, end), b = ScanAnyRects(plainList, pend);
        gSPEndDisplayList(end);
        Walk(hdList, (u32)((end + 1 - hdList) * sizeof(Gfx)));
        u32 findings = Port_GfxWalkFindingCount();
        Check(a.count == 2 && SameEdges(a, b) && b.count > 2 && findings == 0, "HD pictures: a 320x240 RGBA32 page at "
              "factor 4 (1280x960, %zu bytes) is 2 blocks (%d) for the ordinary one's %d strips, the same edges; the "
              "list walks clean (%u)", hd.bytes, a.count, b.count, findings);
        // in a wide window: the same shift and the wide kind of rectangle as the ordinary picture
        Port_PictureSetSetting(PORT_PICTURE_WIDE);
        float aspect0 = Port_PictureFrameAspect();
        Port_PictureSetFrame(1920, 1080);
        float extra = Port_PictureWideExtra();
        HeapPicture small(BORG8_IA8, 42, 17, 4), smallPlain(BORG8_IA8, 42, 17, 0);
        end = N64BorgImageDraw(hdList, &small.header, 2.0f, 200.0f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        pend = N64BorgImageDraw(plainList, &smallPlain.header, 2.0f, 200.0f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        a = ScanAnyRects(hdList, end), b = ScanAnyRects(plainList, pend);
        bool wideKind = false;
        for (const Gfx* g = hdList; g < end; g++) wideKind = wideKind || ((u32)g->words.w0 >> 24) == G_TEXRECT_WIDE;
        Check(extra > 0.0f && wideKind && SameEdges(a, b), "HD pictures: in a wide window (%.1f px a side) the wide "
              "kind of rectangle, at the ordinary picture's place (%d,%d-%d,%d vs %d,%d-%d,%d)", extra, a.minX, a.minY,
              a.maxX, a.maxY, b.minX, b.minY, b.maxX, b.maxY);
        Port_PictureSetFrame((u32)(aspect0 * 240.0f + 0.5f), 240);
        Port_PictureSetSetting(PORT_PICTURE_4_3);
    }
    // the filter: smooth whatever the 2D setting says; crisp when asked; the sky's kind always smooth
    {
        HeapPicture hd(BORG8_IA8, 16, 16, 2);
        Port_Image2DFilter setting0 = Port_Image2DGetSetting();
        Port_Image2DSetSetting(PORT_2D_CRISP);
        int smoothPoints, crispPoints, skyPoints;
        {
            Port_Image2DScope scope(PORT_2D_MENU);
            Gfx* end = N64BorgImageDraw(hdList, &hd.header, 0, 0, 0, 0, 16, 16, 1.0f, 1.0f, 255, 255, 255, 255);
            smoothPoints = CountFilterCommands(hdList, end);
            Port_Image2DSetHDFilter(PORT_2D_CRISP);
            end = N64BorgImageDraw(hdList, &hd.header, 0, 0, 0, 0, 16, 16, 1.0f, 1.0f, 255, 255, 255, 255);
            crispPoints = CountFilterCommands(hdList, end);
        }
        Gfx* end = N64BorgImageDraw(hdList, &hd.header, 0, 0, 0, 0, 16, 16, 1.0f, 1.0f, 255, 255, 255, 255);
        skyPoints = CountFilterCommands(hdList, end);
        Port_Image2DSetHDFilter(-1);
        Port_Image2DSetSetting(setting0);
        Check(smoothPoints == 0 && crispPoints == 1 && skyPoints == 0, "HD pictures: drawn smooth with the 2D filter "
              "set to crisp (%d point-filter commands), crisp when asked (%d), an untagged draw smooth either way (%d)",
              smoothPoints, crispPoints, skyPoints);
    }
    Check(Port_Image2DHDDrawCount() - draws0 == 8, "HD pictures: %u HD draws counted (8)",
          Port_Image2DHDDrawCount() - draws0);
    // an HD font sheet: 3 columns x 2 rows of 12x9 cells at factor 4 (144x72 pixels). A character is as wide as its
    // last column with a pixel that isn't zero, on any row, rounded up to the original's pixels.
    {
        HeapPicture sheet(BORG8_IA8, 36, 18, 4);
        auto mark = [&](int cell, int x, int y, u8 value) {   // cells go down a column first, as the game counts them
            sheet.pixels[(size_t)((cell % 2) * 36 + y) * 144 + (cell / 2) * 48 + x] = value;
        };
        for (int x = 0; x < 20; x++) mark(0, x, 0, 0xF0);   // transparent white on the top row: 20 -> 5
        mark(1, 20, 17, 0xFF);                              // one visible pixel in column 21, mid cell: 21 -> 6
        /* cell 2: nothing -> 0 */
        mark(3, 47, 35, 0xF0);                              // the cell's last pixel: 48 -> 12
        mark(4, 0, 0, 0x01);                                // 1 -> 1
        mark(5, 3, 5, 0xF0);                                // 4 -> 1
        mark(5, 4, 30, 0xF0);                               // 5 -> 2 (the widest row counts)
        u16 sizes[6] = {99, 99, 99, 99, 99, 99};
        FontStruct font{};
        bool ok = Font::SetupBorg8(&font, &sheet.header, sizes, 2, 3);
        Check(ok && sizes[0] == 5 && sizes[1] == 6 && sizes[2] == 0 && sizes[3] == 12 && sizes[4] == 1 && sizes[5] == 2,
              "HD pictures: an HD font sheet's characters measured %u %u %u %u %u %u (5 6 0 12 1 2: the last column "
              "with a pixel that isn't zero, in the original's pixels)", sizes[0], sizes[1], sizes[2], sizes[3],
              sizes[4], sizes[5]);
    }
    Port_PictureSetSetting(shape0);
    sImageHScale = hs;
    sImageVScale = vs;
}

// ---- 2D FILTER: UPSCALED ----

void CheckUpscaled() {
    // the filter itself (port/upscale.h), on made-up pictures
    {
        std::vector<u8> flat(5 * 3 * 4), out;
        for (int i = 0; i < 15; i++) flat[i * 4] = 10, flat[i * 4 + 1] = 200, flat[i * 4 + 2] = 30, flat[i * 4 + 3] = 255;
        bool same = true;
        for (int mode = 0; mode < PORT_UPSCALE_MODES; mode++) {
            Port_UpscaleRgba(flat.data(), 5, 3, 4, (Port_UpscaleMode)mode, true, 0, 0, &out);
            same = same && out.size() == 20 * 12 * 4;
            for (size_t i = 0; same && i < out.size(); i += 4)
                same = abs(out[i] - 10) <= 1 && abs(out[i + 1] - 200) <= 1 && abs(out[i + 2] - 30) <= 1 && out[i + 3] == 255;
        }
        Check(same, "upscaled, the filter: a flat 5x3 picture comes out 20x12 and flat, soft and clean");
        // a hard edge: white on the left, nothing (black, no alpha) on the right
        std::vector<u8> edge(8 * 4 * 4, 0), soft, clean;
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++) memset(&edge[(y * 8 + x) * 4], 255, 4);
        Port_UpscaleRgba(edge.data(), 8, 4, 4, PORT_UPSCALE_SOFT, false, 0, 0, &soft);
        Port_UpscaleRgba(edge.data(), 8, 4, 4, PORT_UPSCALE_CLEAN, false, 0, 0, &clean);
        auto between = [](const std::vector<u8>& v) {   // partly see-through pixels on a middle row
            int n = 0;
            for (int x = 0; x < 32; x++) n += v[(8 * 32 + x) * 4 + 3] > 10 && v[(8 * 32 + x) * 4 + 3] < 245;
            return n;
        };
        bool white = true, ends = soft[8 * 32 * 4 + 3] == 255 && soft[(8 * 32 + 31) * 4 + 3] == 0 &&
                                  clean[8 * 32 * 4 + 3] == 255 && clean[(8 * 32 + 31) * 4 + 3] == 0;
        for (size_t i = 0; i < clean.size(); i += 4)
            if (clean[i + 3] > 0 && clean[i] < 250) white = false;
        Check(ends && between(clean) > 0 && between(clean) < between(soft) && white,
              "upscaled, the filter: a hard edge is %d partly see-through pixels wide soft and %d clean; the white "
              "keeps its colour to the edge (%s)", between(soft), between(clean), white ? "yes" : "no");
        // a slow ramp (a shadow, a gradient) is left as the soft filter gives it
        std::vector<u8> ramp(16 * 2 * 4, 255);
        for (int y = 0; y < 2; y++)
            for (int x = 0; x < 16; x++) ramp[(y * 16 + x) * 4 + 3] = (u8)(x * 17);
        Port_UpscaleRgba(ramp.data(), 16, 2, 4, PORT_UPSCALE_SOFT, false, 0, 0, &soft);
        Port_UpscaleRgba(ramp.data(), 16, 2, 4, PORT_UPSCALE_CLEAN, false, 0, 0, &clean);
        int worst = 0;
        for (size_t i = 3; i < soft.size(); i += 4) worst = std::max(worst, abs((int)soft[i] - (int)clean[i]));
        Check(worst <= 3, "upscaled, the filter: an alpha ramp over 16 pixels is left alone by clean (at most %d of 255 "
              "from soft)", worst);
        // a grid: each cell on its own, so the full cell doesn't reach into the empty one
        std::vector<u8> whole, cells;
        Port_UpscaleRgba(edge.data(), 8, 4, 4, PORT_UPSCALE_SOFT, false, 0, 0, &whole);
        Port_UpscaleRgba(edge.data(), 8, 4, 4, PORT_UPSCALE_SOFT, false, 4, 4, &cells);
        int wholeIn = 0, cellsIn = 0, cellsFull = 0;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 32; x++) {
                if (x >= 16) wholeIn += whole[(y * 32 + x) * 4 + 3] > 0, cellsIn += cells[(y * 32 + x) * 4 + 3] > 0;
                else cellsFull += cells[(y * 32 + x) * 4 + 3] == 255;
            }
        Check(wholeIn > 0 && cellsIn == 0 && cellsFull == 16 * 16, "upscaled, the filter: as a grid of 4x4 cells the "
              "full cell stays full (%d of 256) and the empty one empty (%d pixels touched; as one picture %d)",
              cellsFull, cellsIn, wholeIn);
    }
    // the setting: upscaled is the default; Right goes upscaled, crisp, smooth; Left the other way
    Port_Image2DFilter setting0 = Port_Image2DGetSetting();
    {
        Port_Image2DSetSetting(PORT_2D_UPSCALED);
        std::string texts;
        bool round = kPortImage2DDefault == PORT_2D_UPSCALED;
        const Port_Image2DFilter right[3] = {PORT_2D_CRISP, PORT_2D_SMOOTH, PORT_2D_UPSCALED};
        const Port_Image2DFilter left[3] = {PORT_2D_SMOOTH, PORT_2D_CRISP, PORT_2D_UPSCALED};
        Port_Image2DOptionDir(1);
        for (int i = 0; i < 3; i++) {
            Port_Image2DOptionFlip();
            round = round && Port_Image2DGetSetting() == right[i];
            texts += std::string(i ? ", " : "") + Port_Image2DOptionText();
        }
        Port_Image2DOptionDir(-1);
        for (int i = 0; i < 3; i++) {
            Port_Image2DOptionFlip();
            round = round && Port_Image2DGetSetting() == left[i];
        }
        Port_Image2DOptionDir(1);
        Port_Image2DSetSetting(PORT_2D_SHARP);
        Port_Image2DOptionFlip();
        round = round && Port_Image2DGetSetting() == PORT_2D_UPSCALED;
        Port_Image2DFilter parsed = PORT_2D_SMOOTH;
        round = round && Port_Image2DParseFilter("upscaled", &parsed) && parsed == PORT_2D_UPSCALED;
        Check(round, "upscaled: the default; the options line goes round %s (Left the other way; the CVar's sharp "
              "goes to upscaled)", texts.c_str());
    }
    float hs = sImageHScale, vs = sImageVScale;
    sImageHScale = sImageVScale = 1.0f;
    Port_PictureShape shape0 = Port_PictureGetSetting();
    Port_PictureSetSetting(PORT_PICTURE_4_3);
    Port_Image2DSetSetting(PORT_2D_UPSCALED);
    Port_Image2DDropCopies();
    static Gfx upList[400], plainList[4000];
    {
        Port_Image2DScope scope(PORT_2D_MENU);
        // a white picture: an IA16 copy 4 times the size, one rectangle where the smooth draw's strips are
        HeapPicture white(BORG8_IA8, 42, 17, 0);
        memset(white.pixels, 0xFF, white.bytes);
        Gfx* end = N64BorgImageDraw(upList, &white.header, 100.25f, 50.5f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        Port_Image2DSetSetting(PORT_2D_SMOOTH);
        Gfx* pend = N64BorgImageDraw(plainList, &white.header, 100.25f, 50.5f, 0, 0, 42, 17, 1.0f, 1.0f, 255, 255, 255, 255);
        Port_Image2DSetSetting(PORT_2D_UPSCALED);
        Rects a = ScanAnyRects(upList, end), b = ScanAnyRects(plainList, pend);
        gSPEndDisplayList(end);
        Walk(upList, (u32)((end + 1 - upList) * sizeof(Gfx)));
        u32 findings = Port_GfxWalkFindingCount();
        const Port_Image2DCopy* c = Port_Image2DGetUpscaled(&white.header);
        bool copy = c && c->fmt == G_IM_FMT_IA && c->siz == G_IM_SIZ_16b && c->width == 168 && c->height == 68 &&
                    c->pixels[0] == 0xFF && c->pixels[1] == 0xFF;
        Check(copy && a.count == 1 && SameEdges(a, b) && a.dsdx == fillStep(168, a.minX, a.maxX) && findings == 0 &&
              Port_Image2DSharpGetStats().copies == 1,
              "upscaled: a white 42x17 IA8 picture is drawn from a 168x68 IA16 copy (%s), one rectangle with the "
              "smooth draw's edges (%d,%d-%d,%d vs %d,%d-%d,%d), 4 texels a pixel (%u); the list walks clean (%u)",
              copy ? "yes" : "no", a.minX, a.minY, a.maxX, a.maxY, b.minX, b.minY, b.maxX, b.maxY, a.dsdx, findings);
        // a palette picture: RGBA32, its colours the palette's
        HeapPicture pal(BORG8_CI8, 10, 10, 0);
        u16* colours = (u16*)HALLOC(512, 1);
        memset(colours, 0, 512);
        ((u8*)colours)[2] = 0xF8, ((u8*)colours)[3] = 0x01;   // colour 1: red, opaque (N64 byte order)
        memset(pal.pixels, 1, pal.bytes);
        pal.header.dat.palette = colours;
        c = Port_Image2DGetUpscaled(&pal.header);
        bool rgba = c && c->fmt == G_IM_FMT_RGBA && c->siz == G_IM_SIZ_32b && c->width == 40 && c->pixels[0] == 255 &&
                    c->pixels[1] == 0 && c->pixels[2] == 0 && c->pixels[3] == 255;
        // the source rewritten in place: its copy is dropped (the next draw makes it again)
        u32 before = Port_Image2DSharpGetStats().copies;
        Port_TexMemChanged(pal.pixels + 5, 1);
        u32 after = Port_Image2DSharpGetStats().copies;
        Check(rgba && before == 2 && after == 1, "upscaled: a 10x10 CI8 picture's copy is 40x40 RGBA32 in its "
              "palette's colour (%s); rewritten in place, its copy is dropped (%u -> %u copies)", rgba ? "yes" : "no",
              before, after);
        HFREE(colours, 2);
        // what stays smooth: a photo, a picture over 1024 wide, an HD picture (its own draw)
        u32 made0 = Port_Image2DSharpGetStats().made, hd0 = Port_Image2DHDDrawCount();
        HeapPicture photo(BORG8_RGBA16, 64, 32, 0), wide(BORG8_I8, 1100, 2, 0), hd(BORG8_IA8, 16, 16, 2);
        Port_Image2DMarkPhoto(&photo.header, true);
        end = N64BorgImageDraw(upList, &photo.header, 0, 0, 0, 0, 64, 32, 1.0f, 1.0f, 255, 255, 255, 255);
        Rects ph = ScanAnyRects(upList, end);
        Port_Image2DMarkPhoto(&photo.header, false);
        bool tooWide = Port_Image2DDrawUpscaled(upList, &wide.header, 0, 0, 0, 0, 1100, 2, 1.0f, 1.0f, 255, 255, 255, 255, false) == nullptr;
        N64BorgImageDraw(upList, &hd.header, 0, 0, 0, 0, 16, 16, 1.0f, 1.0f, 255, 255, 255, 255);
        Check(ph.count > 1 && ph.dsdx == 1024 && tooWide && Port_Image2DHDDrawCount() == hd0 + 1 &&
              Port_Image2DSharpGetStats().made == made0,
              "upscaled: a photo is drawn smooth from its own pixels (%d strips), a 1100-wide picture too (%s), an HD "
              "picture by its own draw (%u); no copy made for them (%u)", ph.count, tooWide ? "yes" : "no",
              Port_Image2DHDDrawCount() - hd0, Port_Image2DSharpGetStats().made - made0);
        // a grid (a font sheet, told by Font::LoadFace): the copy's cells don't reach into each other
        HeapPicture sheet(BORG8_IA8, 8, 4, 0), one(BORG8_IA8, 8, 4, 0);
        for (int y = 0; y < 4; y++)
            for (int x = 0; x < 4; x++) sheet.pixels[y * 8 + x] = one.pixels[y * 8 + x] = 0xFF;
        Port_Image2DSetGrid(sheet.pixels, 4, 4);
        const Port_Image2DCopy* g = Port_Image2DGetUpscaled(&sheet.header);
        int gridIn = 0, oneIn = 0;
        for (int y = 0; g && y < 16; y++)
            for (int x = 16; x < 32; x++) gridIn += g->pixels[(y * 32 + x) * 2 + 1] > 0;
        const Port_Image2DCopy* o = Port_Image2DGetUpscaled(&one.header);
        for (int y = 0; o && y < 16; y++)
            for (int x = 16; x < 32; x++) oneIn += o->pixels[(y * 32 + x) * 2 + 1] > 0;
        Check(g && o && gridIn == 0 && oneIn > 0, "upscaled: a picture told to be a grid of 4x4 cells keeps its empty "
              "cell empty (%d pixels touched; %d when it isn't a grid)", gridIn, oneIn);
    }
    // idle: an upscaled copy is kept 1800 retraces
    {
        Port_Image2DDropCopies();
        HeapPicture p(BORG8_IA8, 8, 8, 0);
        Port_Image2DGetUpscaled(&p.header);
        for (int i = 0; i < 1800; i++) Port_Image2DRetrace();
        u32 still = Port_Image2DSharpGetStats().copies;
        Port_Image2DRetrace();
        u32 after = Port_Image2DSharpGetStats().copies;
        Check(still == 1 && after == 0, "upscaled: a copy unused for 1800 retraces is dropped at the 1801st (%u -> %u)",
              still, after);
    }
    Port_Image2DDropCopies();
    Port_Image2DSetSetting(setting0);
    Port_PictureSetSetting(shape0);
    sImageHScale = hs;
    sImageVScale = vs;
}

} // namespace

void CheckGfxWithAssets() {
    Section("A5 G6 combat radar blips");
    Guarded("the combat radar blips", CheckRadarBlips);
}

void CheckGfx(const std::string& dir) {
    Section("A5 G1 display-list walker");
    Guarded("the walker", CheckWalker);
    Section("A5 G3 the frame");
    Guarded("the frame", CheckFrame);
    Section("A5 G3a tile loads read as blocks");
    Guarded("tile loads", CheckTilesAsBlocks);
    Section("A5 G4 screenshots");
    Guarded("screenshots", [&] { CheckScreenshots(dir); });
    Guarded("the last-frame copy", CheckLastFrameCopy);
    Section("A5 G5 texture cache");
    Guarded("the texture cache", CheckTexCache);
    Section("A5 G6 read-backs");
    Guarded("the read-backs", CheckReadback);
    Guarded("the world-only frames", CheckWorldFrames);
    Section("A5 G7 video modes");
    Guarded("the video modes", CheckVideoModes);
    Section("F2 sharp 2D copies");
    Guarded("the sharp copies", CheckSharpCopies);
    Section("HD pictures");
    Guarded("HD pictures", CheckHDPictures);
    Section("2D filter: upscaled");
    Guarded("upscaled", CheckUpscaled);
}
