// PORT: 2D texture filtering (stage F). Code: src/port/image2d.cpp.
//
// The game's 2D (text, icons, portraits, menu frames, the HUD, logos, pictures) is drawn by N64BorgImageDraw
// (src/borg/Image.cpp) as bilinear texture rectangles of small textures; at window resolution they look soft beside
// the 3D: on the N64 the filter's blur was one pixel wide (a texel was a screen pixel); stretched to a window it is
// a smear. One setting (CVar gAmann2DFilter, read by port/main.cpp; docs/PORT_PLAN.md, stage F):
//   upscaled each picture enlarged 4 times by a filter when it is first drawn (port/upscale.h: bicubic, hard edges
//            cleaned), then drawn smooth: THE DEFAULT since 2026-11-23 (Jeremy: "it will look the best"). What a mod's
//            HD picture replaces one at a time (below);
//   crisp    nearest-neighbour (G_TF_POINT for the image's rectangles): the default until then;
//   smooth   the game's bilinear as Fast3D stretches it (three-point, or whatever the CVar gTextureFilter makes of it);
//   sharp    (CVar and scripts only, not in the panel) sharp bilinear: nearest in a texel's body with a one-pixel soft
//            edge (F2: a k-times nearest copy of the image, drawn bilinear; even texels at a fractional scale).
// The draws are told apart by KIND, tagged by the game code that draws them (Port_Image2DScope at the call sites:
// Font, WidgetBorg8, the HUD, the combat widgets, TitleSplash, PauseMenu); an untagged draw (the sky's clouds, which
// must stay soft) is always smooth. The debug window has a per-kind override (not saved).

#pragma once

#include <cstddef>
#include <string>
#include <vector>
#include "typedefs.h"   // (Gfx: typedefs.h brings gbi.h)

enum Port_Image2DKind : u8 {
    PORT_2D_OTHER = 0,   // untagged: the sky (Clouds, Skyobjects) and anything new; always vanilla
    PORT_2D_TEXT,        // Font: glyphs from the font sheets
    PORT_2D_MENU,        // WidgetBorg8: icons, portraits, frames, buttons, cursors
    PORT_2D_HUD,         // the field HUD: sundial, portraits, compass
    PORT_2D_COMBAT,      // the combat widgets: portraits, the radar
    PORT_2D_LOGO,        // the title's splash logos
    PORT_2D_PICTURE,     // full-screen and painted pictures: the pause snapshot, menu backgrounds, big widget images
    PORT_2D_PHOTO,       // a captured frame shown small and stretched (the save slot's 64x32 picture): always smooth
    PORT_2D_KINDS
};
enum Port_Image2DFilter : u8 { PORT_2D_SMOOTH = 0, PORT_2D_SHARP, PORT_2D_CRISP, PORT_2D_UPSCALED, PORT_2D_FILTERS };
constexpr Port_Image2DFilter kPortImage2DDefault = PORT_2D_UPSCALED;   // (also the CVar's default, port/main.cpp)

// The kind of the 2D draws inside a scope (nested scopes restore the outer kind when they end).
struct Port_Image2DScope {
    explicit Port_Image2DScope(Port_Image2DKind kind);
    ~Port_Image2DScope();
    Port_Image2DKind saved;
};
Port_Image2DKind Port_Image2DCurrentKind();

// The setting (gAmann2DFilter; kPortImage2DDefault until set).
void Port_Image2DSetSetting(Port_Image2DFilter filter);
Port_Image2DFilter Port_Image2DGetSetting();
// The options menu's line (stage G): "2D FILTER: UPSCALED" / "CRISP" / "SMOOTH"; Left/Right go round the three
// (sharp, CVar-only, shows as "Sharp" and goes to upscaled). The game can't see the config, so the program gives a
// saver (port/main.cpp) that writes the CVar; none in the harness.
const char* Port_Image2DOptionText();
void Port_Image2DOptionFlip();
void Port_Image2DOptionDir(int dir);   // the way the next flip goes: 1 Right (the default), -1 Left (the options page)
void Port_Image2DSetSaver(void (*saver)(Port_Image2DFilter filter));
// The debug window's per-kind override: a filter, or -1 for none (the setting decides).
void Port_Image2DSetOverride(Port_Image2DKind kind, int filter);
int Port_Image2DGetOverride(Port_Image2DKind kind);
// The filter a draw of this kind gets now (PORT_2D_OTHER and PORT_2D_PHOTO: always smooth).
Port_Image2DFilter Port_Image2DFilterFor(Port_Image2DKind kind);
// A photo: a picture header whose draws are PORT_2D_PHOTO whatever scope they are in (the save slot's picture in the
// Controller Pak menus, 64x32 stretched to 104x78: crisp makes uneven blocks of it). Marked by the code that makes
// the header, unmarked before it is freed.
void Port_Image2DMarkPhoto(const void* borg8Header, bool photo);
bool Port_Image2DIsPhoto(const void* borg8Header);

const char* Port_Image2DKindName(Port_Image2DKind kind);       // "other", "text", "menu", ...
const char* Port_Image2DFilterName(Port_Image2DFilter filter);   // "smooth", "sharp", "crisp"
bool Port_Image2DParseFilter(const std::string& word, Port_Image2DFilter* filter);   // (also the old words vanilla, pixel)
bool Port_Image2DParseKind(const std::string& word, Port_Image2DKind* kind);

// Draws counted per kind and filter (N64BorgImageDraw), since the last report; a log line (nothing when none).
void Port_Image2DCountDraw(Port_Image2DKind kind, Port_Image2DFilter filter);
u32 Port_Image2DDrawCount(Port_Image2DKind kind, Port_Image2DFilter filter);
void Port_Image2DReport();

// ---- Sharp mode (F2; src/port/image2d_sharp.cpp) ----
// A copy of the image with every texel repeated kx by ky times (k = the final scale rounded, 1-8; 4-bit pictures
// widen to 8 or 16 bits so a copy's texel is addressable: I4 -> I8, IA4 -> IA16, CI4 -> CI8 with a 256-colour
// palette), drawn by the game's own bilinear rectangle path with the tile coordinates times k and dsdx/dtdy divided
// by k: Fast3D then samples a texel's body unblended and blends only at its edge. Copies are kept by source (pixels,
// palette, format, size) and k, dropped when the texture cache is told the source was freed or rewritten
// (Port_TexMemFreed/Changed call Port_Image2DTexMemChanged) and when unused for 600 retraces; a dropped copy is
// reported to the texture cache like freed game memory.
struct Borg8Header;
void Port_Image2DSetFrameScale(float x, float y);   // frame pixels per game-screen pixel (the program, each frame)
void Port_Image2DGetFrameScale(float* x, float* y);
// The whole draw, as N64BorgImageDraw would do it (the same arguments; xScale/yScale before sImageHScale). Returns
// nullptr, nothing written, when the vanilla path should draw it instead (k would be 1, or an unknown format).
Gfx* Port_Image2DDrawSharp(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v,
                           float xScale, float yScale, u8 red, u8 green, u8 blue, u8 alpha);
void Port_Image2DTexMemChanged(const void* p, size_t bytes);   // from the texture cache's hooks
void Port_Image2DRetrace();                                    // once a retrace (Port_SchedRetrace)
void Port_Image2DDropCopies();                                 // all of them (a setting change, the checks)
bool Port_Image2DOwns(uintptr_t addr);                         // inside a copy (the walker: not a segment address)
struct Port_Image2DCopy {   // (the checks)
    u8 fmt, siz;            // G_IM_FMT_*, G_IM_SIZ_* of the copy
    u16 width, height;      // texels
    u8 kx, ky;
    const u8* pixels;
    const u16* palette;     // CI: 256 entries (the source's own for CI8, a widened one for CI4)
};
const Port_Image2DCopy* Port_Image2DGetCopy(Borg8Header* borg8, u8 kx, u8 ky);   // made if needed; nullptr if it can't be
// (U72) A picture's pixels as red, green, blue, alpha bytes, row by row (an HD picture's own k-times pixels; `w`, `h`
// set to their size). False for a format it can't read.
bool Port_Image2DDecode(const Borg8Header* borg8, std::vector<u8>* rgba, int* w, int* h);
struct Port_Image2DSharpStats {
    u32 copies;     // kept now
    u64 bytes;      // their pixels
    u32 made, dropped, blocks;   // copies made and dropped, tile blocks drawn, since the start
};
Port_Image2DSharpStats Port_Image2DSharpGetStats();

// ---- Upscaled (src/port/image2d_sharp.cpp, port/upscale.h) ----
// The original's picture enlarged 4 times by the filter, kept like a sharp copy (by source; dropped when the source
// is freed or rewritten, and when unused for 1800 retraces) and drawn by the same blocks. White pictures the game
// tints (IA and I formats) become IA16, the others RGBA32. A font sheet's cells are enlarged one by one
// (Port_Image2DSetGrid, told by Font::LoadFace). nullptr, nothing written, when the smooth path should draw it
// instead: an HD picture (its own draw), one over 1024 pixels wide, an unknown format.
Gfx* Port_Image2DDrawUpscaled(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v,
                              float xScale, float yScale, u8 red, u8 green, u8 blue, u8 alpha, bool wide);
const Port_Image2DCopy* Port_Image2DGetUpscaled(Borg8Header* borg8);   // made if needed (the checks)
// (U88) On (the game, set by port/main.cpp; off for a script and the Linux check): a copy the draw needs that isn't
// made yet is enlarged by a helper thread, the picture drawn smooth meanwhile (a frame or so), so a menu's first
// opening doesn't stand still while its pictures are enlarged. Port_Image2DGetUpscaled always makes it at once.
void Port_Image2DSetAsyncUpscale(bool on);
void Port_Image2DSetGrid(const void* pixels, u16 cellW, u16 cellH);    // the picture at `pixels` is a grid of cells
// The filter's kind: 1 clean (the default), 0 soft; -1: back to the default (AMANN_UPSCALER=soft makes that soft, to
// compare by eye). A change drops the copies.
void Port_Image2DSetUpscaleMode(int mode);
int Port_Image2DUpscaleMode();

// ---- HD pictures (include/borg/borg8.h Borg8_PortScale; docs/formats/borg8-image.md) ----
// A picture a mod redrew at k times the size (k in its header, its Width and Height the original's) is drawn from
// its own pixels into the rectangle the original would fill: the sharp mode's draw with the picture in the copy's
// place. Smooth (bilinear) unless AMANN_HD_FILTER=crisp or Port_Image2DSetHDFilter says otherwise; the 2D filter
// setting is for the original's pictures.
// The picture as the draw sees it; false for an ordinary picture or one that can't be drawn this way.
bool Port_Image2DDescribeHD(const Borg8Header* borg8, Port_Image2DCopy* out);
// The whole draw (N64BorgImageDraw's arguments after its wide-window step; `wide`: the wide kind of rectangle).
// nullptr, nothing written, if it can't be.
Gfx* Port_Image2DDrawHD(Gfx* g, Borg8Header* borg8, float x, float y, u16 xOff, u16 yOff, u16 h, u16 v, float xScale,
                        float yScale, u8 red, u8 green, u8 blue, u8 alpha, bool wide);
Port_Image2DFilter Port_Image2DHDFilterFor(Port_Image2DKind kind);
void Port_Image2DSetHDFilter(int filter);   // PORT_2D_SMOOTH or PORT_2D_CRISP; anything else: back to the default
u32 Port_Image2DHDDrawCount();              // HD draws since the start (the checks, the log)
// (U66) Every HD draw of the next whole frame written to `path` (one line each: the part of the picture, where and
// how big on screen, the side shift, the copy's size): an F11 report takes one (text-draws.txt), to compare how the
// same letter is drawn on two screens.
void Port_Image2DTraceNextFrame(const std::string& path);

// `render <height>` (port/script.h): the frame height a script asked for, for screenshots at several sizes (0: the
// window's own); the program takes it before the next frame and sets libultraship's "advanced resolution" CVars.
void Port_Image2DRequestRenderHeight(int height);
bool Port_Image2DTakeRenderHeight(int* height);
