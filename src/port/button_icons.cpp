// PORT (U50, Q61, the art audit): BUTTON ICONS (port/button_icons.h).
#include "port/button_icons.h"
#include "port/pad.h"
#include "port/controls_help.h"
#include "port/image2d.h"
#include "port/port_log.h"
#include "borg/borg8.h"
#include "globals.h"
#include <cctype>
#include <cstdio>
#include <cstring>

namespace {

bool sEnabled = false;
void (*sSaver)(bool) = nullptr;

// The N64 button of each icon character (0x7F A ... 0x89 R); 0: none (the D-pad's cross stays). 0x83 is C-up and 0x84
// C-down, as the font draws them (U52b, 2026-11-26: 0x84 shows a down triangle on Windows; ui/font.h had them the
// other way round, and U50 labelled them so)
const u16 kIconBits[11] = { 0x8000, 0x4000, 0x0002, 0x0001, 0x0008, 0x0004, 0x1000, 0, 0x2000, 0x0020, 0x0010 };

// The labels, per device, looked up once and again after a binding changes
char sLabels[2][11][8];
bool sLabelsOk = false;

// Short names for the keys whose names are long; others are cut to three letters
const char* Short(const char* name) {
    static const struct { const char* name; const char* shortName; } kShort[] = {
        { "SPACE", "SPC" }, { "LEFT SHIFT", "SHF" }, { "RIGHT SHIFT", "SHF" }, { "LSHIFT", "SHF" }, { "RSHIFT", "SHF" },
        { "SHIFT", "SHF" }, { "RETURN", "ENT" }, { "ENTER", "ENT" }, { "ESCAPE", "ESC" }, { "BACKSPACE", "BKS" },
        { "LEFT CTRL", "CTL" }, { "RIGHT CTRL", "CTL" }, { "LCTRL", "CTL" }, { "RCTRL", "CTL" }, { "CTRL", "CTL" },
        { "LEFT ALT", "ALT" }, { "RIGHT ALT", "ALT" }, { "MENU", "MENU" }, { "BACK", "BACK" }, { "START", "MENU" } };
    for (auto& s : kShort)
        if (strcmp(name, s.name) == 0) return s.shortName;
    if (strncmp(name, "RIGHT STICK", 11) == 0) return "RS";   // (a stick's push: the stick)
    if (strncmp(name, "LEFT STICK", 10) == 0) return "LS";
    return nullptr;
}

void Build() {
    for (int d = 0; d < 2; d++)
        for (int i = 0; i < 11; i++) {
            sLabels[d][i][0] = '\0';
            if (!kIconBits[i]) continue;
            char text[96];
            Port_PadBindingText(kIconBits[i], text, sizeof text);
            Port_ButtonIconLabelFrom((u8)(0x7F + i), text, d, sLabels[d][i]);
        }
    sLabelsOk = true;
    Port_Log("button icons: pad A=%s B=%s C-down=%s C-up=%s Z=%s START=%s; keys A=%s B=%s C-down=%s START=%s",
             sLabels[1][0], sLabels[1][1], sLabels[1][5], sLabels[1][4], sLabels[1][8], sLabels[1][6], sLabels[0][0],
             sLabels[0][1], sLabels[0][5], sLabels[0][6]);
}

}  // namespace

void Port_ButtonIconLabelFrom(u8 chara, const char* bindingText, int device, char* out) {
    out[0] = '\0';
    if (chara < 0x7F || chara > 0x89 || !kIconBits[chara - 0x7F] || !bindingText) return;
    const char* sep = strstr(bindingText, " / ");
    if (!sep) return;
    char part[64];
    if (device) snprintf(part, sizeof part, "%.*s", (int)(sep - bindingText), bindingText);
    else snprintf(part, sizeof part, "%s", sep + 3);
    char* comma = strchr(part, ',');   // (the first binding)
    if (comma) *comma = '\0';
    if (!part[0] || strcmp(part, "-") == 0 || part[0] == '(') return;   // (none, or the Linux check's stub)
    for (char* p = part; *p; p++) *p = (char)toupper((unsigned char)*p);
    const char* s = Short(part);
    if (s) snprintf(out, 8, "%s", s);
    else snprintf(out, 8, "%.3s", part);
}

bool Port_ButtonIconFaceColour(const char* label, u8* r, u8* g, u8* b) {
    if (!label || !label[0] || label[1]) return false;
    switch (label[0]) {   // (a pad's face buttons: Xbox's colours)
        case 'A': *r = 90, *g = 200, *b = 70; return true;
        case 'B': *r = 225, *g = 70, *b = 55; return true;
        case 'X': *r = 70, *g = 135, *b = 235; return true;
        case 'Y': *r = 240, *g = 200, *b = 50; return true;
    }
    return false;
}

// (U98g) a plain colour for the labels drawn meanwhile (Port_ButtonIconTintScope), else the face buttons' own
static bool sTint = false;
static u8 sTintR, sTintG, sTintB;
Port_ButtonIconTintScope::Port_ButtonIconTintScope(u8 r, u8 g, u8 b) : was(sTint), r0(sTintR), g0(sTintG), b0(sTintB) {
    sTint = true, sTintR = r, sTintG = g, sTintB = b;
}
Port_ButtonIconTintScope::~Port_ButtonIconTintScope() { sTint = was, sTintR = r0, sTintG = g0, sTintB = b0; }

bool Port_ButtonIconDraw(FontStruct* font, Gfx** gg, u8 chara, int x, int y, float scaleX, float scaleY, u8 alpha) {
    if (!sEnabled || chara < 0x7F || chara > 0x89 || !font || !font->currFont) return false;
    if (!sLabelsOk) Build();
    int device = Port_ControlsDevice();
    const char* label = sLabels[device ? 1 : 0][chara - 0x7F];
    if (!label[0]) return false;
    int rows = font->substruct0[font->fontIndex].rows;
    int iconIndex = Port_FontCellOf(chara);
    int cellW = font->kerning[iconIndex];   // (the icon's width: the label fits in it)
    int labelW = 0;
    for (const char* p = label; *p; p++) {
        if (Port_FontCellOf((u8)*p) == PORT_FONT_NO_CELL) return false;   // (a letter the font lacks: the game's icon)
        labelW += font->kerning[Port_FontCellOf((u8)*p)];
    }
    if (labelW <= 0 || cellW <= 0) return false;
    float s = (float)cellW / labelW;   // (as a share of the text's scale)
    if (s > 1.0f) s = 1.0f;
    float sx = scaleX * s, sy = scaleY * s;
    float left = x + (cellW * scaleX - labelW * sx) / 2.0f;
    float top = y + (font->charH * scaleY - font->charH * sy) / 2.0f;
    u8 r, g, b;
    if (sTint) r = sTintR, g = sTintG, b = sTintB;   // (U98g)
    else if (!Port_ButtonIconFaceColour(label, &r, &g, &b)) Font::GetButtonColor(chara - 0x7F, &r, &g, &b);
    Port_Image2DScope port2d(PORT_2D_TEXT);
    for (const char* p = label; *p; p++) {
        int index = Port_FontCellOf((u8)*p);
        int u = (index / rows) * font->charW, v = (index % rows) * font->charH;
        *gg = N64BorgImageDraw(*gg, font->currFont, left, top, u, v, font->kerning[index] + u, v + font->charH, sx, sy,
                               r, g, b, alpha);
        left += font->kerning[index] * sx;
    }
    return true;
}

Gfx* Port_ButtonIconBadge(Gfx* g, u8 chara, int x0, int y0, int x1, int y1, int clipX0, int clipX1, bool brackets) {
    FontStruct* font = gGlobals.scene.font;
    if (!sEnabled || chara < 0x7F || chara > 0x89 || !font || !font->currFont || x1 <= x0 || y1 <= y0) return g;
    if (!sLabelsOk) Build();
    const char* label = sLabels[Port_ControlsDevice() ? 1 : 0][chara - 0x7F];
    if (!label[0]) return g;
    char wrapped[16];   // (U98g: "(K)")
    if (brackets) {
        snprintf(wrapped, sizeof wrapped, "(%s)", label);
        label = wrapped;
    }
    int labelW = 0;
    for (const char* p = label; *p; p++) {
        if (Port_FontCellOf((u8)*p) == PORT_FONT_NO_CELL) return g;
        labelW += font->kerning[Port_FontCellOf((u8)*p)];
    }
    if (labelW <= 0) return g;
    // (U70, Jeremy 2026-11-28: "make the K with no bg ... and use brown color": the player's button drawn bare, in the
    // brown of the page's DETAILS, centred in its place. Was a dark key cap: U50, U69b's plate)
    float w = (float)(x1 - x0 - 2), h = (float)(y1 - y0 - 2);
    float s = w / labelW;
    if (h / font->charH < s) s = h / font->charH;
    float left = x0 + 1 + (w - labelW * s) / 2.0f, top = y0 + 1 + (h - font->charH * s) / 2.0f;
    u8 r, gr, b;
    r = 127, gr = 71, b = 61;   // (U70: the brown of DETAILS, measured on Jeremy's screenshot)
    int rows = font->substruct0[font->fontIndex].rows;
    Port_Image2DScope port2d(PORT_2D_TEXT);
    for (const char* p = label; *p; p++) {
        int index = Port_FontCellOf((u8)*p);
        int u = (index / rows) * font->charW, v = (index % rows) * font->charH;
        // (U75, B106: clipped to the page's span, as the page's own widgets: the K showed alone on the black screen
        // before the after-battle page and as the menu closed)
        float gl = left, gr0 = left + font->kerning[index] * s;
        int u0 = u, u1 = font->kerning[index] + u;
        if (gl < clipX0) {
            int cut = (int)((clipX0 - gl) / s + 0.999f);
            u0 += cut;
            gl += cut * s;
        }
        if (gr0 > clipX1) u1 -= (int)((gr0 - clipX1) / s + 0.999f);
        if (u1 > u0)
            g = N64BorgImageDraw(g, font->currFont, gl, top, u0, v, u1, v + font->charH, s, s, r, gr, b, 255);
        left += font->kerning[index] * s;
    }
    return g;
}

void Port_ButtonIconsSetEnabled(bool on) { sEnabled = on; }
bool Port_ButtonIconsEnabled() { return sEnabled; }
const char* Port_ButtonIconsOptionText() { return sEnabled ? "BUTTON ICONS: YOURS" : "BUTTON ICONS: ORIGINAL"; }
void Port_ButtonIconsOptionFlip() {
    sEnabled = !sEnabled;
    if (sSaver) sSaver(sEnabled);
    Port_Log("options: button icons %s", sEnabled ? "yours" : "original");
}
void Port_ButtonIconsSetSaver(void (*saver)(bool)) { sSaver = saver; }
void Port_ButtonIconsDirty() { sLabelsOk = false; }
