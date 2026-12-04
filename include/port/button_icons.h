// Q61 (U50, the art audit): BUTTON ICONS. The game's texts carry the N64's buttons as icons in the font (characters
// 0x7F-0x89: A, B, the four C buttons, Start, the D-pad, Z, L, R; ui/font.h): "DETAILS" with the yellow C-down
// triangle. With BUTTON ICONS: YOURS each icon shows what the player presses for that N64 button instead, on the
// device used last (the controls pop-up's: port/controls_help.h): the pad's name (C-down: X, Z: LT, Start: MENU) or
// the first key bound to it (K). Until Jeremy's icons exist the stand-in is the name in the font's letters, drawn
// inside the icon's own cell (scaled down to fit, centred), so a line wraps exactly as before; a pad's face button
// in its own colour (A green, B red, X blue, Y yellow), anything else in the icon's colour. The D-pad's icon stays
// (a cross on every pad). ORIGINAL (the default) draws the game's icons. Nothing a button does changes.
// Code: src/port/button_icons.cpp; the font's three draws (src/ui/font.cpp), the setting (OptionsConfig.cpp's
// Controls group, the CVar gAmannButtonIcons in port/main.cpp), the cache dropped when a binding changes (pad.cpp).
#pragma once
#include "ui/font.h"

// The font's draw of character `chara` at (x, y): true when it drew the stand-in in the icon's place (the caller
// then draws nothing; it was not clipped).
bool Port_ButtonIconDraw(FontStruct* font, Gfx** gg, u8 chara, int x, int y, float scaleX, float scaleY, u8 alpha);

// An icon painted into a picture (the party pages' background, BORG8_PauseBGStats, has "DETAILS" with the C-down
// button at (282-290, 211-219)): with YOURS the player's button for `chara`, bare, in the page's brown, centred in
// (x0, y0)-(x1, y1) in the game's screen (U70); nothing with ORIGINAL or without a name.
Gfx* Port_ButtonIconBadge(Gfx* g, u8 chara, int x0, int y0, int x1, int y1, int clipX0 = -32768, int clipX1 = 32767,
                          bool brackets = false);   // (U98g: "(K)")
// (U98g, Jeremy's report 2026-12-03-195908: the inventory tabs' (Y) "should be Brown like the K") While one lives, the
// labels drawn in the icons' place take this colour instead of the face buttons' own.
struct Port_ButtonIconTintScope {
    Port_ButtonIconTintScope(u8 r, u8 g, u8 b);
    ~Port_ButtonIconTintScope();
    bool was;
    u8 r0, g0, b0;
};

// The setting (Controls: BUTTON ICONS: ORIGINAL / YOURS)
void Port_ButtonIconsSetEnabled(bool on);
bool Port_ButtonIconsEnabled();
const char* Port_ButtonIconsOptionText();
void Port_ButtonIconsOptionFlip();
void Port_ButtonIconsSetSaver(void (*saver)(bool));
// A binding changed: the names are looked up again.
void Port_ButtonIconsDirty();

// For the data check: the label for icon `chara` from a binding text ("<pad> / <keys>", as Port_PadBindingText
// writes it), on `device` (0 the keys, 1 the pad); "" keeps the game's icon. `out` at least 8 bytes.
void Port_ButtonIconLabelFrom(u8 chara, const char* bindingText, int device, char* out);
// The colour for a label (the face buttons' own; others false: the icon's colour)
bool Port_ButtonIconFaceColour(const char* label, u8* r, u8* g, u8* b);
