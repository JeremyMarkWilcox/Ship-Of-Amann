// PORT: sprinting (stage I0): see port/sprint.h.
#include "port/sprint.h"
#include "port/port_log.h"
#include "port/picture.h"        // (U84) the note at the window's right edge when wide
#include "port/shadow_plate.h"
#include "globals.h"
#include "ui/font.h"
#include "gameclasses/PlayerData.h"

namespace {
bool sAllowed = true;
bool sOn = false;
float sFactor = 1.0f;       // the current pace
const float kTop = 2.0f;    // full sprint: twice the pace
const float kRamp = 1.0f / 30.0f;   // the pace changes by this per frame: 1 -> 2 in half a second
} // namespace

void Port_SprintSetAllowed(bool allowed) {
    sAllowed = allowed;
    if (!allowed) sOn = false;
}
bool Port_SprintAllowed() {
    return sAllowed;
}
static void (*sSaver)(bool) = nullptr;
const char* Port_SprintOptionText() {
    return sAllowed ? "SPRINT: ON" : "SPRINT: OFF";
}
void Port_SprintOptionFlip() {
    Port_SprintSetAllowed(!sAllowed);
    if (sSaver) sSaver(sAllowed);
    Port_Log("options: sprint %s", sAllowed ? "allowed" : "off");
}
void Port_SprintSetSaver(void (*saver)(bool)) {
    sSaver = saver;
}
namespace { int sShow = 0; }   // (U84) frames the note has left
void Port_SprintToggle() {
    bool was = sOn;
    Port_SprintSet(!sOn);
    if (sOn != was) sShow = 150;   // (the key: a script's or the panel's change shows nothing)
}
void Port_SprintSet(bool on) {
    if (!sAllowed) on = false;
    if (on == sOn) return;
    sOn = on;
    Port_Log("sprint %s", on ? "on" : "off");
}
bool Port_SprintOn() {
    return sOn;
}
float Port_SprintFactor() {
    return sFactor;
}
float Port_SprintStep(s16 delta) {
    if (delta <= 0) return sFactor;
    for (s16 i = 0; i < delta; i++) {
        if (sOn && sFactor < kTop) sFactor = sFactor + kRamp > kTop ? kTop : sFactor + kRamp;
        if (!sOn && sFactor > 1.0f) sFactor = sFactor - kRamp < 1.0f ? 1.0f : sFactor - kRamp;
    }
    return sFactor;
}

Gfx* Port_SprintDraw(Gfx* g) {   // (U84) see port/sprint.h
    if (sShow <= 0 || !font_pointer) return g;
    sShow--;
    if (gGlobals.playerCharStruct.gameStateB != GameStateB_3) return g;   // (as the autosave's note: only on the map)
    Port_PictureSideScope portSide(Port_PictureEdgeSide(1));
    // (U85, Jeremy's report 2026-12-01-165135: "SprintON" / "SprintOff" should have a space): the font's space draws
    // next to nothing at this scale, so the two words are drawn apart with the quest line's gap (guide.cpp)
    const char* word2 = sOn ? "ON" : "OFF";
    const float scale = 0.65f;
    const int gap = 4;
    int w1 = Font::GetWidthScaled(font_pointer, (char*)"SPRINT", scale);
    int w = w1 + gap + Font::GetWidthScaled(font_pointer, (char*)word2, scale);
    int x1 = 306, y0 = 24, x0 = x1 - w - 6, y1 = y0 + 12;   // (between the autosave's, 10, and the recording's, 38)
    u8 a = sShow < 30 ? (u8)(sShow * 255 / 30) : 255;      // (fades over its last half second)
    g = Port_ShadowPlate(g, x0, y0, x1, y1, (u8)(a * 220 / 255));
    Color32 keep = font_pointer->col;
    font_pointer->col.R = font_pointer->col.G = font_pointer->col.B = 225;
    font_pointer->col.A = a;
    Font::PrintMain(font_pointer, &g, (char*)"SPRINT", x0 + 3, y0 + 3, 0, 320, 0, 0, 320, 240, scale, scale);
    Font::PrintMain(font_pointer, &g, (char*)word2, x0 + 3 + w1 + gap, y0 + 3, 0, 320, 0, 0, 320, 240, scale, scale);
    font_pointer->col = keep;
    return g;
}

