// PORT: 2D texture filtering (stage F2), sharp mode: the k-times copies and the draw that uses them. See
// include/port/image2d.h for what it does and why.

#include "port/image2d.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "borg/borg8.h"
#include "engine/graphics.h"
#include "port/port_log.h"
#include "port/tex_cache.h"
#include "port/upscale.h"
#include "port/gfx_readback.h"
#include "port/picture.h"   // (U66) the side shift, in the trace
#include <cstdio>
#include <string>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

extern float sImageHScale, sImageVScale;   // src/borg/Image.cpp: screen size / 320x240

namespace {

struct Copy {
    const void* src;        // the source's pixels (the key)
    const u16* srcPalette;  // and palette (CI)
    u16 srcFormat;          // BORG8_*
    u16 width, height;      // the source's size
    u8 kx, ky;
    u8 upscaled;            // 0: every texel repeated (sharp); 1: enlarged by the filter (upscaled)
    Port_Image2DCopy out;
    std::vector<u8> pixels;
    std::vector<u16> palette;   // CI4: the 16 colours in a 256-entry palette
    u32 lastUsed;               // retrace
    size_t srcBytes;            // the source's pixel bytes (for the hooks)
};

std::vector<Copy*> sCopies;
float sFrameScaleX = 4.5f, sFrameScaleY = 4.5f;   // 1080p-like until the program says (the Linux harness)
u32 sRetrace = 0;
Port_Image2DSharpStats sStats = {};
u32 sHDDraws = 0;            // HD pictures drawn (Port_Image2DDrawHD), since the start
std::string sTracePath;      // (U66) the next frame's HD draws go to this file
FILE* sTrace = nullptr;
int sTraceState = 0;         // 0 none; 1 waiting for a frame's start; 2 writing this frame
int sHDFilterOverride = -1;   // Port_Image2DSetHDFilter (the checks and scripts); -1: none
bool sDropping = false;   // reentry guard: dropping a copy reports its memory to the texture cache, which calls us

constexpr u32 kIdleRetraces = 600;   // a copy unused this long is dropped
constexpr u32 kIdleUpscaled = 1800;  // an upscaled one (dearer to make: a page takes 0.1-0.2 s)
constexpr int kUpscale = 4;          // the upscaled copies' factor
struct Grid {                        // a picture that is a grid of cells (a font sheet): Port_Image2DSetGrid
    const void* pixels;
    u16 cellW, cellH;
};
std::vector<Grid> sGrids;
int sUpscaleMode = -1;               // Port_Image2DSetUpscaleMode; -1: the default
constexpr int kMaxK = 8;
constexpr int kMaxWidth = 4096;      // the texture image command's width field (12 bits)
constexpr int kBlock = 1016;         // texels per tile load, each axis (the tile fields are 12 bits of 10.2, and
                                     // the tile's line field 9 bits of 8-byte words: 1016 x 4 bytes = 508 words)

int BytesPerTexel8(u16 format) {   // of the source, times 2 (so 4-bit is 1)
    switch (format) {
        case BORG8_RBGA32: return 8;
        case BORG8_RGBA16: case BORG8_IA16: return 4;
        case BORG8_CI8: case BORG8_IA8: case BORG8_I8: return 2;
        case BORG8_CI4: case BORG8_IA4: case BORG8_I4: return 1;
    }
    return 0;
}

// The copy's format and bytes per texel; false for an unknown source format.
bool CopyFormat(u16 format, u8* fmt, u8* siz, int* bytes) {
    switch (format) {
        case BORG8_RBGA32: *fmt = G_IM_FMT_RGBA; *siz = G_IM_SIZ_32b; *bytes = 4; return true;
        case BORG8_RGBA16: *fmt = G_IM_FMT_RGBA; *siz = G_IM_SIZ_16b; *bytes = 2; return true;
        case BORG8_IA16: case BORG8_IA4: *fmt = G_IM_FMT_IA; *siz = G_IM_SIZ_16b; *bytes = 2; return true;
        case BORG8_CI8: case BORG8_CI4: *fmt = G_IM_FMT_CI; *siz = G_IM_SIZ_8b; *bytes = 1; return true;
        case BORG8_IA8: *fmt = G_IM_FMT_IA; *siz = G_IM_SIZ_8b; *bytes = 1; return true;
        case BORG8_I8: case BORG8_I4: *fmt = G_IM_FMT_I; *siz = G_IM_SIZ_8b; *bytes = 1; return true;
    }
    return false;
}

// One source texel as the copy's bytes (N64 byte order kept; 4-bit widened as Fast3D would show it).
void Texel(const u8* row, int x, u16 format, u8* out) {
    switch (format) {
        case BORG8_RBGA32: memcpy(out, row + x * 4, 4); break;
        case BORG8_RGBA16: case BORG8_IA16: memcpy(out, row + x * 2, 2); break;
        case BORG8_CI8: case BORG8_IA8: case BORG8_I8: out[0] = row[x]; break;
        case BORG8_CI4: case BORG8_I4: {
            u8 n = (row[x >> 1] >> ((x & 1) ? 0 : 4)) & 0xF;
            out[0] = format == BORG8_I4 ? (u8)(n * 0x11) : n;
            break;
        }
        case BORG8_IA4: {
            u8 n = (row[x >> 1] >> ((x & 1) ? 0 : 4)) & 0xF;
            out[0] = (u8)((n >> 1) * 0x24);   // intensity, 3 bits (as Fast3D scales it)
            out[1] = (n & 1) ? 0xFF : 0;      // alpha, 1 bit
            break;
        }
    }
}

void Drop(size_t i) {
    Copy* c = sCopies[i];
    sCopies[i] = sCopies.back();
    sCopies.pop_back();
    sStats.copies--;
    sStats.bytes -= c->pixels.size();
    sStats.dropped++;
    sDropping = true;   // Fast3D must forget the copy's addresses too
    Port_TexMemFreed(c->pixels.data(), c->pixels.size());
    if (!c->palette.empty()) Port_TexMemFreed(c->palette.data(), c->palette.size() * 2);
    sDropping = false;
    delete c;
}

Copy* Find(Borg8Header* b, u8 kx, u8 ky, u8 upscaled = 0) {
    for (Copy* c : sCopies)
        if (c->upscaled == upscaled && c->src == b->dat.offset && c->srcPalette == b->dat.palette && c->srcFormat == b->dat.format &&
            c->width == b->dat.Width && c->height == b->dat.Height && c->kx == kx && c->ky == ky)
            return c;
    return nullptr;
}

Copy* Make(Borg8Header* b, u8 kx, u8 ky) {
    u8 fmt, siz;
    int bytes;
    if (!CopyFormat(b->dat.format, &fmt, &siz, &bytes) || !b->dat.offset || b->dat.Width == 0 || b->dat.Height == 0)
        return nullptr;
    if ((b->dat.format == BORG8_CI8 || b->dat.format == BORG8_CI4) && !b->dat.palette) return nullptr;
    Copy* c = new Copy;
    c->src = b->dat.offset;
    c->srcPalette = b->dat.palette;
    c->srcFormat = b->dat.format;
    c->width = b->dat.Width;
    c->height = b->dat.Height;
    c->kx = kx;
    c->ky = ky;
    c->upscaled = 0;
    c->lastUsed = sRetrace;
    int srcStride = (b->dat.Width * BytesPerTexel8(b->dat.format) + 1) / 2;
    c->srcBytes = (size_t)srcStride * b->dat.Height;
    u32 w = (u32)b->dat.Width * kx, h = (u32)b->dat.Height * ky;
    c->pixels.resize((size_t)w * h * bytes);
    const u8* src = (const u8*)b->dat.offset;
    u8 texel[4];
    for (u32 y = 0; y < b->dat.Height; y++) {
        const u8* row = src + (size_t)y * srcStride;
        u8* out = c->pixels.data() + (size_t)y * ky * w * bytes;
        for (u32 x = 0; x < b->dat.Width; x++) {
            Texel(row, x, b->dat.format, texel);
            for (int i = 0; i < kx; i++) memcpy(out + ((size_t)x * kx + i) * bytes, texel, bytes);
        }
        for (int j = 1; j < ky; j++) memcpy(out + (size_t)j * w * bytes, out, (size_t)w * bytes);
    }
    if (b->dat.format == BORG8_CI4) {
        c->palette.assign(256, 0);
        memcpy(c->palette.data(), b->dat.palette, 16 * 2);
    }
    c->out.fmt = fmt;
    c->out.siz = siz;
    c->out.width = (u16)w;
    c->out.height = (u16)h;
    c->out.kx = kx;
    c->out.ky = ky;
    c->out.pixels = c->pixels.data();
    c->out.palette = fmt == G_IM_FMT_CI ? (c->palette.empty() ? b->dat.palette : c->palette.data()) : nullptr;
    sCopies.push_back(c);
    sStats.copies++;
    sStats.bytes += c->pixels.size();
    sStats.made++;
    return c;
}

// A palette's or an RGBA16 pixel's colour (N64 byte order) as four bytes.
inline void Rgba5551(const u8* p, u8* out) {
    u32 v = (u32)p[0] << 8 | p[1];
    out[0] = (u8)(((v >> 11) & 31) * 255 / 31);
    out[1] = (u8)(((v >> 6) & 31) * 255 / 31);
    out[2] = (u8)(((v >> 1) & 31) * 255 / 31);
    out[3] = (v & 1) ? 255 : 0;
}

// The picture as red, green, blue, alpha bytes. `white`: an intensity format (the pictures the game tints).
bool DecodeRgba(const Borg8Header* b, std::vector<u8>* rgba, bool* white) {
    int w = b->dat.Width, h = b->dat.Height;
    u16 format = b->dat.format;
    const u8* src = (const u8*)b->dat.offset;
    const u8* pal = (const u8*)b->dat.palette;
    if ((format == BORG8_CI8 || format == BORG8_CI4) && !pal) return false;
    int stride = (w * BytesPerTexel8(format) + 1) / 2;
    if (stride == 0) return false;
    *white = format == BORG8_IA16 || format == BORG8_IA8 || format == BORG8_I8 || format == BORG8_IA4 || format == BORG8_I4;
    rgba->resize((size_t)w * h * 4);
    for (int y = 0; y < h; y++) {
        const u8* row = src + (size_t)y * stride;
        u8* o = rgba->data() + (size_t)y * w * 4;
        for (int x = 0; x < w; x++, o += 4) {
            u8 n = (row[x >> 1] >> ((x & 1) ? 0 : 4)) & 0xF;   // (the 4-bit formats' texel)
            switch (format) {
                case BORG8_RBGA32: memcpy(o, row + x * 4, 4); break;
                case BORG8_RGBA16: Rgba5551(row + x * 2, o); break;
                case BORG8_IA16: o[0] = o[1] = o[2] = row[x * 2]; o[3] = row[x * 2 + 1]; break;
                case BORG8_CI8: Rgba5551(pal + row[x] * 2, o); break;
                case BORG8_IA8: o[0] = o[1] = o[2] = (u8)((row[x] >> 4) * 0x11); o[3] = (u8)((row[x] & 0xF) * 0x11); break;
                case BORG8_I8: o[0] = o[1] = o[2] = o[3] = row[x]; break;
                case BORG8_CI4: Rgba5551(pal + n * 2, o); break;
                case BORG8_IA4: o[0] = o[1] = o[2] = (u8)((n >> 1) * 0x24); o[3] = (n & 1) ? 0xFF : 0; break;
                case BORG8_I4: o[0] = o[1] = o[2] = o[3] = (u8)(n * 0x11); break;
                default: return false;
            }
        }
    }
    return true;
}

Port_UpscaleMode UpscaleMode() {
    static const bool soft = [] {
        const char* e = getenv("AMANN_UPSCALER");
        return e && strcmp(e, "soft") == 0;
    }();
    if (sUpscaleMode >= 0) return sUpscaleMode ? PORT_UPSCALE_CLEAN : PORT_UPSCALE_SOFT;
    return soft ? PORT_UPSCALE_SOFT : PORT_UPSCALE_CLEAN;
}

// The work of an upscaled copy: the picture read (on the main thread: the game's memory), then enlarged (on the
// helper thread when async, U88), then made a copy (on the main thread again).
struct UpJob {
    const void* src;
    const u16* srcPalette;
    u16 srcFormat, width, height;
    size_t srcBytes;
    bool white;
    int cellW, cellH;
    Port_UpscaleMode mode;
    std::vector<u8> rgba, big;
    std::atomic<bool> done{false};
    u32 asked;   // (the retrace a draw last asked for it: one not asked for in 120 is thrown away)
};

bool SameSource(const UpJob& j, const Borg8Header* b) {
    return j.src == b->dat.offset && j.srcPalette == b->dat.palette && j.srcFormat == b->dat.format &&
           j.width == b->dat.Width && j.height == b->dat.Height;
}

// The picture read for enlarging; nullptr when the smooth path should draw it.
std::shared_ptr<UpJob> PrepareUpscaled(Borg8Header* b) {
    if (!b->dat.offset || b->dat.Width == 0 || b->dat.Height == 0 || (u32)b->dat.Width * kUpscale > (u32)kMaxWidth)
        return nullptr;
    auto j = std::make_shared<UpJob>();
    j->white = false;
    if (!DecodeRgba(b, &j->rgba, &j->white)) return nullptr;
    j->src = b->dat.offset;
    j->srcPalette = b->dat.palette;
    j->srcFormat = b->dat.format;
    j->width = b->dat.Width;
    j->height = b->dat.Height;
    j->srcBytes = (size_t)((b->dat.Width * BytesPerTexel8(b->dat.format) + 1) / 2) * b->dat.Height;
    j->cellW = j->cellH = 0;
    for (const Grid& g : sGrids)
        if (g.pixels == b->dat.offset) j->cellW = g.cellW, j->cellH = g.cellH;
    j->mode = UpscaleMode();
    return j;
}

void RunUpscaled(UpJob* j) {
    Port_UpscaleRgba(j->rgba.data(), j->width, j->height, kUpscale, j->mode, !j->white, j->cellW, j->cellH, &j->big);
    j->rgba.clear();
    j->rgba.shrink_to_fit();
}

// The enlarged picture made a copy: IA16 for a white picture, RGBA32 for the others.
Copy* AddUpscaled(UpJob* j) {
    std::vector<u8>& big = j->big;
    bool white = j->white;
    Copy* c = new Copy;
    c->src = j->src;
    c->srcPalette = j->srcPalette;
    c->srcFormat = j->srcFormat;
    c->width = j->width;
    c->height = j->height;
    c->kx = c->ky = kUpscale;
    c->upscaled = 1;
    c->lastUsed = sRetrace;
    c->srcBytes = j->srcBytes;
    u32 w = (u32)j->width * kUpscale, h = (u32)j->height * kUpscale;
    if (white) {
        c->pixels.resize((size_t)w * h * 2);
        for (size_t i = 0, n = (size_t)w * h; i < n; i++) {
            c->pixels[i * 2] = big[i * 4];
            c->pixels[i * 2 + 1] = big[i * 4 + 3];
        }
    } else {
        c->pixels.swap(big);
    }
    c->out.fmt = white ? G_IM_FMT_IA : G_IM_FMT_RGBA;
    c->out.siz = white ? G_IM_SIZ_16b : G_IM_SIZ_32b;
    c->out.width = (u16)w;
    c->out.height = (u16)h;
    c->out.kx = c->out.ky = kUpscale;
    c->out.pixels = c->pixels.data();
    c->out.palette = nullptr;
    sCopies.push_back(c);
    sStats.copies++;
    sStats.bytes += c->pixels.size();
    sStats.made++;
    return c;
}

// The picture enlarged now (the checks, a script's run, async off).
Copy* MakeUpscaled(Borg8Header* b) {
    std::shared_ptr<UpJob> j = PrepareUpscaled(b);
    if (!j) return nullptr;
    RunUpscaled(j.get());
    return AddUpscaled(j.get());
}

// U88 (the first opening of a menu stood still 100-170 ms in a Debug build, 20-40 in a Release one, making its
// pictures' upscaled copies; found by the hitch catcher, 2026-12-01): with async on (the game, not a script: the
// main loop says), a copy not made yet is enlarged by a helper thread while the picture draws smooth; a frame or so
// later the copy is there. The helper only ever touches its job's own vectors; the game's memory is read on the main
// thread, and a job whose source is freed or rewritten meanwhile, or made under another filter, is thrown away.
bool sAsync = false;
std::vector<std::shared_ptr<UpJob>> sJobs;   // (the main thread's list: queued, running or done)
struct Helper {
    std::mutex lock;
    std::condition_variable wake;
    std::deque<std::shared_ptr<UpJob>> queue;
    bool started = false;
};
Helper* sHelper = nullptr;   // (never freed: the thread may still be running as the program ends)
void HelperLoop(Helper* h) {
    for (;;) {
        std::shared_ptr<UpJob> j;
        {
            std::unique_lock<std::mutex> g(h->lock);
            h->wake.wait(g, [h] { return !h->queue.empty(); });
            j = std::move(h->queue.front());
            h->queue.pop_front();
        }
        if (j.use_count() > 1) RunUpscaled(j.get());   // (the main thread dropped it: not worth the time)
        j->done.store(true, std::memory_order_release);
    }
}
void QueueUpscaled(const std::shared_ptr<UpJob>& j) {
    if (!sHelper) sHelper = new Helper;
    std::lock_guard<std::mutex> g(sHelper->lock);
    if (!sHelper->started) {
        std::thread(HelperLoop, sHelper).detach();
        sHelper->started = true;
    }
    sHelper->queue.push_back(j);
    sHelper->wake.notify_one();
}
void DropJobsIf(bool (*test)(const UpJob&, uintptr_t, uintptr_t), uintptr_t a, uintptr_t b) {
    for (size_t i = 0; i < sJobs.size();) {
        if (test(*sJobs[i], a, b)) sJobs[i] = sJobs.back(), sJobs.pop_back();
        else i++;
    }
}

// The draw's copy: there already, finished by the helper, or asked of it (nullptr meanwhile: drawn smooth).
Copy* UpscaledForDraw(Borg8Header* b) {
    Copy* c = Find(b, kUpscale, kUpscale, 1);
    if (c || !sAsync) return c ? c : MakeUpscaled(b);
    for (size_t i = 0; i < sJobs.size(); i++) {
        if (!SameSource(*sJobs[i], b)) continue;
        sJobs[i]->asked = sRetrace;
        if (!sJobs[i]->done.load(std::memory_order_acquire)) return nullptr;
        std::shared_ptr<UpJob> j = sJobs[i];
        sJobs[i] = sJobs.back(), sJobs.pop_back();
        if (j->mode != UpscaleMode() || j->big.empty()) return nullptr;   // (asked again next frame)
        return AddUpscaled(j.get());
    }
    std::shared_ptr<UpJob> j = PrepareUpscaled(b);
    if (!j) return nullptr;
    j->asked = sRetrace;
    sJobs.push_back(j);
    QueueUpscaled(j);
    return nullptr;
}

// k for a final scale (frame pixels per source texel): rounded, 1-8, and the copy no wider than the image command allows.
int ChooseK(float scale, u16 size) {
    int k = (int)(scale + 0.5f);
    if (k > kMaxK) k = kMaxK;
    while (k > 1 && (u32)size * k > (u32)kMaxWidth) k--;
    return k < 1 ? 1 : k;
}

// An image's right or bottom edge (10.2) rounded up to a whole pixel, as Image.cpp's PortRectEnd.
inline s32 RectEnd(float v) {
    s32 end = (s32)v;
    if ((float)end < v) end++;
    return (end + 3) & ~3;
}

} // namespace

bool Port_Image2DDecode(const Borg8Header* borg8, std::vector<u8>* rgba, int* w, int* h) {   // (U72)
    if (!borg8 || !borg8->dat.offset || !rgba || !w || !h) return false;
    int k = Borg8_PortScale(&borg8->dat);
    if (k > 1) {   // an HD picture: IA16 or RGBA32, k times the size
        int W = borg8->dat.Width * k, H = borg8->dat.Height * k;
        const u8* p = (const u8*)borg8->dat.offset;
        rgba->resize((size_t)W * H * 4);
        for (size_t i = 0; i < (size_t)W * H; i++) {
            u8* o = rgba->data() + i * 4;
            if (borg8->dat.format == BORG8_IA16) o[0] = o[1] = o[2] = p[i * 2], o[3] = p[i * 2 + 1];
            else if (borg8->dat.format == BORG8_RBGA32) memcpy(o, p + i * 4, 4);
            else return false;
        }
        *w = W, *h = H;
        return true;
    }
    bool white;
    if (!DecodeRgba(borg8, rgba, &white)) return false;
    *w = borg8->dat.Width, *h = borg8->dat.Height;
    return true;
}

void Port_Image2DSetFrameScale(float x, float y) {
    if (x > 0 && y > 0) {
        sFrameScaleX = x;
        sFrameScaleY = y;
    }
}
void Port_Image2DGetFrameScale(float* x, float* y) {
    *x = sFrameScaleX;
    *y = sFrameScaleY;
}

const Port_Image2DCopy* Port_Image2DGetCopy(Borg8Header* borg8, u8 kx, u8 ky) {
    if (kx < 1 || ky < 1 || kx > kMaxK || ky > kMaxK) return nullptr;
    Copy* c = Find(borg8, kx, ky);
    if (!c) c = Make(borg8, kx, ky);
    if (!c) return nullptr;
    c->lastUsed = sRetrace;
    return &c->out;
}

// The draw both ways share: the part (xOff, yOff)-(h, v) of the picture, given in the picture's own pixels, drawn at
// (x, y) from `c`, whose texels are 1/kx by 1/ky of one (sx, sy: game-screen pixels per picture pixel, sImageHScale
// in). `wide`: the rectangles are the wide kind, as Image.cpp's (a left edge past 0 is kept, not clamped).
static Gfx* DrawBlocks(Gfx* g, const Port_Image2DCopy* c, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v, float sx,
                       float sy, u8 red, u8 green, u8 blue, u8 alpha, bool wide) {
    int kx = c->kx, ky = c->ky;
    int bytes = c->siz == G_IM_SIZ_32b ? 4 : c->siz == G_IM_SIZ_16b ? 2 : 1;
    gDPPipeSync(g++);
    gDPSetPrimColor(g++, 0, 0, red, green, blue, alpha);
    if (c->fmt == G_IM_FMT_CI) {
        gDPSetTextureLUT(g++, G_TT_RGBA16);
        gDPLoadTLUT_pal256(g++, c->palette);
        gDPLoadSync(g++);
    } else {
        gDPSetTextureLUT(g++, G_TT_NONE);
    }
    // the screen rectangle, as the vanilla path places it (10.2, truncated at the top left; the far edges rounded
    // up to whole pixels); the copy's texels are sx/kx screen pixels wide
    s32 leftFixed = (s32)(x * sImageHScale * 4.0f);
    float left = wide ? (float)leftFixed : (float)(s16)leftFixed, top = (float)(s32)(y * sImageVScale * 4.0f);
    float pxX = sx / kx, pxY = sy / ky;
    s32 dsdx = (s32)(1024.0f / pxX + 0.5f), dtdy = (s32)(1024.0f / pxY + 0.5f);
    if (dsdx > 0x7FFF) dsdx = 0x7FFF;
    if (dtdy > 0x7FFF) dtdy = 0x7FFF;
    int cx0 = xOff * kx, cx1 = h * kx, cy0 = yOff * ky, cy1 = v * ky;
    for (int by = cy0; by < cy1; by += kBlock) {
        int by1 = by + kBlock < cy1 ? by + kBlock : cy1;
        float t0 = top + (float)(by - cy0) * pxY * 4.0f, t1 = top + (float)(by1 - cy0) * pxY * 4.0f;
        // (the far edges rounded up to a whole pixel as the vanilla draw does: a picture starting part-way into a pixel
        // is drawn up to 3/4 of a pixel wider, its last column smeared by the clamp; the side shift is whole since U67)
        s32 bottom = by1 == cy1 ? RectEnd(t1) : (s32)t1;
        // (U75, B105: the quest guide's 0.65 text: a glyph 4.55 pixels wide drawn 5 wide smeared its last column, an
        // "e" with a square tail. A part in one block is now stretched to its rounded edge, the rectangle unchanged)
        s32 stepT = dtdy;
        if (by == cy0 && by1 == cy1 && bottom > (s32)t0) {
            stepT = (s32)((float)(by1 - by) * 4096.0f / (float)(bottom - (s32)t0) + 0.5f);
            if (stepT > 0x7FFF) stepT = 0x7FFF;
        }
        for (int bx = cx0; bx < cx1; bx += kBlock) {
            int bx1 = bx + kBlock < cx1 ? bx + kBlock : cx1;
            float l0 = left + (float)(bx - cx0) * pxX * 4.0f, l1 = left + (float)(bx1 - cx0) * pxX * 4.0f;
            s32 right = bx1 == cx1 ? RectEnd(l1) : (s32)l1;
            s32 stepS = dsdx;
            if (bx == cx0 && bx1 == cx1 && right > (s32)l0) {
                stepS = (s32)((float)(bx1 - bx) * 4096.0f / (float)(right - (s32)l0) + 0.5f);
                if (stepS > 0x7FFF) stepS = 0x7FFF;
            }
            // the block is loaded from its own row, at most 8 texels before its first (an even address: a marked one
            // would be read as a segment address; the tile's coordinates stay small), rows the copy's width apart
            int uls = bx & 7;
            const u8* block = c->pixels + ((size_t)by * c->width + (bx - uls)) * bytes;
            if (c->siz == G_IM_SIZ_32b) {
                gDPLoadTextureTile(g++, block, G_IM_FMT_RGBA, G_IM_SIZ_32b, c->width, 0, uls, 0, uls + bx1 - bx - 1,
                                   by1 - by - 1, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                                   G_TX_NOLOD);
            } else if (c->siz == G_IM_SIZ_16b) {
                gDPLoadTextureTile(g++, block, c->fmt, G_IM_SIZ_16b, c->width, 0, uls, 0, uls + bx1 - bx - 1,
                                   by1 - by - 1, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                                   G_TX_NOLOD);
            } else {
                gDPLoadTextureTile(g++, block, c->fmt, G_IM_SIZ_8b, c->width, 0, uls, 0, uls + bx1 - bx - 1,
                                   by1 - by - 1, 0, G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                                   G_TX_NOLOD);
            }
            gDPSetTileSize(g++, G_TX_RENDERTILE, 0, 0, (bx1 - bx - 1) << G_TEXTURE_IMAGE_FRAC,
                           (by1 - by - 1) << G_TEXTURE_IMAGE_FRAC);
            if (wide) {
                gSPWideTextureRectangle(g++, (s32)l0, (s32)t0, right, bottom, G_TX_RENDERTILE, 0, 0, stepS, stepT);
            } else {
                gSPScisTextureRectangle(g++, (s32)l0, (s32)t0, right, bottom, G_TX_RENDERTILE, 0, 0, stepS, stepT);
            }
            sStats.blocks++;
        }
    }
    return g;
}

Gfx* Port_Image2DDrawSharp(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v,
                           float xScale, float yScale, u8 red, u8 green, u8 blue, u8 alpha) {
    float sx = xScale * sImageHScale, sy = yScale * sImageVScale;   // game-screen pixels per source texel
    if (!(sx > 0) || !(sy > 0) || h <= xOff || v <= yOff) return nullptr;
    if (Borg8_PortScale(&borg8->dat) > 1) return nullptr;   // an HD picture has its own draw (Port_Image2DDrawHD)
    int kx = ChooseK(sx * sFrameScaleX, borg8->dat.Width), ky = ChooseK(sy * sFrameScaleY, borg8->dat.Height);
    if (kx == 1 && ky == 1) return nullptr;   // the copy would be the image itself: the vanilla path
    const Port_Image2DCopy* c = Port_Image2DGetCopy(borg8, (u8)kx, (u8)ky);
    if (!c) return nullptr;
    return DrawBlocks(g, c, x, y, xOff, yOff, h, v, sx, sy, red, green, blue, alpha, false);
}

// ---- Upscaled ----
const Port_Image2DCopy* Port_Image2DGetUpscaled(Borg8Header* borg8) {
    if (Borg8_PortScale(&borg8->dat) > 1 || Port_GfxIsKeptFrame(borg8->dat.offset)) return nullptr;
    Copy* c = Find(borg8, kUpscale, kUpscale, 1);
    if (!c) c = MakeUpscaled(borg8);
    if (!c) return nullptr;
    c->lastUsed = sRetrace;
    return &c->out;
}

void Port_Image2DSetAsyncUpscale(bool on) {   // (U88)
    sAsync = on;
    if (!on) sJobs.clear();
}

Gfx* Port_Image2DDrawUpscaled(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v,
                              float xScale, float yScale, u8 red, u8 green, u8 blue, u8 alpha, bool wide) {
    float sx = xScale * sImageHScale, sy = yScale * sImageVScale;
    if (!(sx > 0) || !(sy > 0) || h <= xOff || v <= yOff) return nullptr;
    if (Borg8_PortScale(&borg8->dat) > 1 || Port_GfxIsKeptFrame(borg8->dat.offset)) return nullptr;
    Copy* cc = UpscaledForDraw(borg8);
    if (!cc) return nullptr;
    cc->lastUsed = sRetrace;
    const Port_Image2DCopy* c = &cc->out;
    return DrawBlocks(g, c, x, y, xOff, yOff, h, v, sx, sy, red, green, blue, alpha, wide);
}

void Port_Image2DSetGrid(const void* pixels, u16 cellW, u16 cellH) {
    if (!pixels) return;
    for (Grid& g : sGrids)
        if (g.pixels == pixels) {
            g.cellW = cellW, g.cellH = cellH;
            return;
        }
    sGrids.push_back({pixels, cellW, cellH});
}

void Port_Image2DSetUpscaleMode(int mode) {
    int next = mode == 0 || mode == 1 ? mode : -1;
    if (next == sUpscaleMode) return;
    sUpscaleMode = next;
    Port_Image2DDropCopies();
}
int Port_Image2DUpscaleMode() {
    return UpscaleMode() == PORT_UPSCALE_CLEAN ? 1 : 0;
}

// ---- HD pictures (borg8.h Borg8_PortScale; docs/formats/borg8-image.md) ----
// The picture's own pixels are the k-times picture: the draw above with them in the copy's place.
bool Port_Image2DDescribeHD(const Borg8Header* borg8, Port_Image2DCopy* out) {
    int k = Borg8_PortScale(&borg8->dat);
    int bytes;
    if (k < 2 || !borg8->dat.offset || borg8->dat.Width == 0 || borg8->dat.Height == 0) return false;
    switch (borg8->dat.format) {   // (no 4-bit HD pictures: the converter refuses them)
        case BORG8_CI4: case BORG8_IA4: case BORG8_I4: return false;
    }
    if (!CopyFormat(borg8->dat.format, &out->fmt, &out->siz, &bytes)) return false;
    if (out->fmt == G_IM_FMT_CI && !borg8->dat.palette) return false;
    if ((u32)borg8->dat.Width * k > (u32)kMaxWidth) return false;
    out->width = (u16)(borg8->dat.Width * k);
    out->height = (u16)(borg8->dat.Height * k);
    out->kx = out->ky = (u8)k;
    out->pixels = (const u8*)borg8->dat.offset;
    out->palette = out->fmt == G_IM_FMT_CI ? borg8->dat.palette : nullptr;
    return true;
}

Gfx* Port_Image2DDrawHD(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v, float xScale,
                        float yScale, u8 red, u8 green, u8 blue, u8 alpha, bool wide) {
    float sx = xScale * sImageHScale, sy = yScale * sImageVScale;
    Port_Image2DCopy hd;
    if (!(sx > 0) || !(sy > 0) || h <= xOff || v <= yOff || !Port_Image2DDescribeHD(borg8, &hd)) return nullptr;
    sHDDraws++;
    if (sTrace && sTraceState == 2)   // (U66)
        fprintf(sTrace, "borg %d k %d x %.3f y %.3f part (%u,%u)-(%u,%u) scale %.4f x %.4f screen-per-pixel %.4f x %.4f "
                        "wide %d side %.3f left10.2 %d colour %u,%u,%u,%u\n",
                (int)borg8->head.index, (int)hd.kx, x, y, xOff, yOff, h, v, xScale, yScale, sx, sy, (int)wide,
                Port_PictureSideShift(), (int)(x * sImageHScale * 4.0f), red, green, blue, alpha);
    return DrawBlocks(g, &hd, x, y, xOff, yOff, h, v, sx, sy, red, green, blue, alpha, wide);
}

u32 Port_Image2DHDDrawCount() {
    return sHDDraws;
}

// The filter an HD picture is drawn with: smooth unless AMANN_HD_FILTER=crisp (to compare the two by eye). A painted
// picture's pixels are about a frame pixel wide at 4x and 1080p, where point sampling would give its lines uneven
// widths; the sky and photos stay smooth as ever.
Port_Image2DFilter Port_Image2DHDFilterFor(Port_Image2DKind kind) {
    static const bool crisp = [] {
        const char* e = getenv("AMANN_HD_FILTER");
        return e && strcmp(e, "crisp") == 0;
    }();
    if (sHDFilterOverride >= 0 && kind != PORT_2D_OTHER && kind != PORT_2D_PHOTO)
        return (Port_Image2DFilter)sHDFilterOverride;
    return crisp && kind != PORT_2D_OTHER && kind != PORT_2D_PHOTO ? PORT_2D_CRISP : PORT_2D_SMOOTH;
}
void Port_Image2DSetHDFilter(int filter) {
    sHDFilterOverride = filter == PORT_2D_CRISP || filter == PORT_2D_SMOOTH ? filter : -1;
}

void Port_Image2DTexMemChanged(const void* p, size_t bytes) {
    if (sDropping || !p || !bytes) return;
    uintptr_t start = (uintptr_t)p, end = start + bytes;
    for (size_t i = 0; i < sGrids.size();) {   // a freed sheet's grid is forgotten (its memory may be another picture's next)
        uintptr_t g = (uintptr_t)sGrids[i].pixels;
        if (g >= start && g < end) sGrids[i] = sGrids.back(), sGrids.pop_back();
        else i++;
    }
    DropJobsIf([](const UpJob& j, uintptr_t s, uintptr_t e) {   // (U88) a job whose source changed is thrown away
        uintptr_t s0 = (uintptr_t)j.src, s1 = s0 + j.srcBytes;
        bool hit = s0 < e && s < s1;
        if (!hit && j.srcPalette) {
            uintptr_t p0 = (uintptr_t)j.srcPalette, p1 = p0 + (j.srcFormat == BORG8_CI4 ? 32 : 512);
            hit = p0 < e && s < p1;
        }
        return hit;
    }, start, end);
    if (sCopies.empty()) return;
    for (size_t i = 0; i < sCopies.size();) {
        Copy* c = sCopies[i];
        uintptr_t s0 = (uintptr_t)c->src, s1 = s0 + c->srcBytes;
        bool hit = s0 < end && start < s1;
        if (!hit && c->srcPalette) {
            uintptr_t p0 = (uintptr_t)c->srcPalette, p1 = p0 + (c->srcFormat == BORG8_CI4 ? 32 : 512);
            hit = p0 < end && start < p1;
        }
        if (hit) Drop(i);
        else i++;
    }
}

void Port_Image2DTraceNextFrame(const std::string& path) {   // (U66)
    sTracePath = path;
    sTraceState = 1;
}

void Port_Image2DRetrace() {
    sRetrace++;
    if (sTraceState == 2) {   // (U66) the traced frame is over
        if (sTrace) fclose(sTrace);
        sTrace = nullptr;
        sTraceState = 0;
        Port_Log("2D: the frame's HD draws written to %s", sTracePath.c_str());
    } else if (sTraceState == 1) {
        sTrace = fopen(sTracePath.c_str(), "w");
        if (sTrace) fprintf(sTrace, "image hscale %.4f vscale %.4f, wide extra %.3f\n", sImageHScale, sImageVScale,
                            Port_PictureWideExtra());
        sTraceState = sTrace ? 2 : 0;
    }
    for (size_t i = 0; i < sCopies.size();) {
        if (sRetrace - sCopies[i]->lastUsed > (sCopies[i]->upscaled ? kIdleUpscaled : kIdleRetraces)) Drop(i);
        else i++;
    }
    for (size_t i = 0; i < sJobs.size();) {   // (U88) a job its picture stopped asking for
        if (sRetrace - sJobs[i]->asked > 120) sJobs[i] = sJobs.back(), sJobs.pop_back();
        else i++;
    }
}

bool Port_Image2DOwns(uintptr_t addr) {
    for (const Copy* c : sCopies) {
        uintptr_t p = (uintptr_t)c->pixels.data();
        if (addr >= p && addr < p + c->pixels.size()) return true;
        if (!c->palette.empty()) {
            p = (uintptr_t)c->palette.data();
            if (addr >= p && addr < p + c->palette.size() * 2) return true;
        }
    }
    return false;
}

void Port_Image2DDropCopies() {
    sJobs.clear();   // (U88: a filter change; the helper finishes what it holds, unused)
    while (!sCopies.empty()) Drop(sCopies.size() - 1);
}

Port_Image2DSharpStats Port_Image2DSharpGetStats() {
    return sStats;
}
