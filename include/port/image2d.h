// PORT: 2D texture filtering (stage F). Code: src/port/image2d.cpp.
//
// The game's 2D (text, icons, portraits, menu frames, the HUD, logos, pictures) is drawn by N64BorgImageDraw
// (src/borg/Image.cpp) as bilinear texture rectangles of small textures; at window resolution they look soft beside
// the 3D. This is a quality-of-life toggle, vanilla the default (docs/PORT_PLAN.md, stage F):
//   vanilla  the game's bilinear (Fast3D's three-point, or whatever the CVar gTextureFilter makes of it);
//   sharp    sharp bilinear: nearest in a texel's body with a one-pixel soft edge (F2: a k-times nearest copy of the
//            image, drawn bilinear; the same as nearest at whole scales, even texels at 4.5x or 0.8x);
//   pixel    nearest-neighbour (G_TF_POINT for the image's rectangles; uneven texels at fractional scales).
// The draws are told apart by KIND, tagged by the game code that draws them (Port_Image2DScope at the call sites:
// Font, WidgetBorg8, the HUD, the combat widgets, TitleSplash, PauseMenu); an untagged draw (the sky's clouds, which
// must stay soft) is always vanilla. Two saved settings (CVars, read by port/main.cpp): gAmann2DFilter for the
// pixel-art kinds (text, menu, HUD, combat, logo) and gAmann2DPictures for the pictures (the pause snapshot, painted
// backgrounds), plus a per-kind override for the debug window (not saved).

#pragma once

#include <string>
#include "typedefs.h"

enum Port_Image2DKind : u8 {
    PORT_2D_OTHER = 0,   // untagged: the sky (Clouds, Skyobjects) and anything new; always vanilla
    PORT_2D_TEXT,        // Font: glyphs from the font sheets
    PORT_2D_MENU,        // WidgetBorg8: icons, portraits, frames, buttons, cursors
    PORT_2D_HUD,         // the field HUD: sundial, portraits, compass
    PORT_2D_COMBAT,      // the combat widgets: portraits, the radar
    PORT_2D_LOGO,        // the title's splash logos
    PORT_2D_PICTURE,     // full-screen and painted pictures: the pause snapshot, menu backgrounds, big widget images
    PORT_2D_KINDS
};
enum Port_Image2DFilter : u8 { PORT_2D_VANILLA = 0, PORT_2D_SHARP, PORT_2D_PIXEL, PORT_2D_FILTERS };

// The kind of the 2D draws inside a scope (nested scopes restore the outer kind when they end).
struct Port_Image2DScope {
    explicit Port_Image2DScope(Port_Image2DKind kind);
    ~Port_Image2DScope();
    Port_Image2DKind saved;
};
Port_Image2DKind Port_Image2DCurrentKind();

// The settings: `pictures` false is gAmann2DFilter, true gAmann2DPictures.
void Port_Image2DSetSetting(bool pictures, Port_Image2DFilter filter);
Port_Image2DFilter Port_Image2DGetSetting(bool pictures);
// The debug window's per-kind override: a filter, or -1 for none (the setting decides).
void Port_Image2DSetOverride(Port_Image2DKind kind, int filter);
int Port_Image2DGetOverride(Port_Image2DKind kind);
// The filter a draw of this kind gets now (PORT_2D_OTHER: always vanilla).
Port_Image2DFilter Port_Image2DFilterFor(Port_Image2DKind kind);

const char* Port_Image2DKindName(Port_Image2DKind kind);       // "other", "text", "menu", ...
const char* Port_Image2DFilterName(Port_Image2DFilter filter);   // "vanilla", "sharp", "pixel"
bool Port_Image2DParseFilter(const std::string& word, Port_Image2DFilter* filter);
bool Port_Image2DParseKind(const std::string& word, Port_Image2DKind* kind);

// Draws counted per kind and filter (N64BorgImageDraw), since the last report; a log line (nothing when none).
void Port_Image2DCountDraw(Port_Image2DKind kind, Port_Image2DFilter filter);
u32 Port_Image2DDrawCount(Port_Image2DKind kind, Port_Image2DFilter filter);
void Port_Image2DReport();

// `render <height>` (port/script.h): the frame height a script asked for, for screenshots at several sizes (0: the
// window's own); the program takes it before the next frame and sets libultraship's "advanced resolution" CVars.
void Port_Image2DRequestRenderHeight(int height);
bool Port_Image2DTakeRenderHeight(int* height);
