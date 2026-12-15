// PORT (L9): hold Start for 1.5 seconds to skip a conversation to its next question. See include/port/dialog_skip.h.
#include "port/dialog_skip.h"
#include "port/boot.h"
#include "port/sched.h"   // (U93: the retraces a hold has lasted)
#include "port/port_log.h"
#include "port/shadow_plate.h"   // U69
#include "globals.h"
#include "dialogue/dialoug.h"
#include "ui/font.h"
#include "ui/widgets/BaseWidget.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include <cstdio>

Gfx* DrawRectangle(Gfx* gfx, u16 x, u16 y, u16 x1, u16 y1, u8 red, u8 green, u8 blue, u8 alpha);

namespace {
int sHold = 0;               // retraces Start has been held for (U93; controller reads before)
u32 sHoldFrom = 0;           // (U93) the retrace the hold began at
bool sSkipping = false;
bool sNeedRelease = false;   // after a skip ends: Start must be let go before the next hold counts
u32 sRead = 0;
const u16 kStart = 0x1000, kA = 0x8000;
const int kShowAfter = 30;   // (half a second: a tap shows nothing)
u32 Retraces() {
    OSSched* s = Port_GameScheduler();
    return s ? s->retraceCount : 0;
}

// A conversation is running: a scene (the dialogue game state) or talking to someone on the map (that runs in the
// walking state, its box a widget over the map).
bool InConversation() {
    if (!Port_GameBooted() || !dialougemode_pointer) return false;
    if (gGlobals.gameStateA == GameStateA_Dialog) return dialougemode_pointer->state == 1;
    return gGlobals.gameStateA == GameStateA_1 && gGlobals.playerCharStruct.gameStateB == GameStateB_3;
}

// The box shows two or more answers to choose from (a question, as against a line or a single "go on" answer).
bool AtQuestion() {
    DialougeClass* d = gGlobals.scene.diaClass;
    if (!d || !d->menu || !d->menuShown || d->paused) return false;
    DiaMenuSub* sub = (DiaMenuSub*)d->menu->substruct;
    if (!sub || !sub->scrollMenu || !sub->scrollMenu->substruct) return false;
    return ((WSMSub*)sub->scrollMenu->substruct)->numChoices >= 2;
}

void Stop(const char* why) {
    if (sSkipping) Port_Log("conversation skip: stopped (%s)", why);
    sSkipping = false;
    sHold = 0;
    sNeedRelease = true;
}
} // namespace

void Port_DialogSkipPad(u16* buttons) {
    bool start = (*buttons & kStart) != 0;
    if (!start) sNeedRelease = false;
    if (!InConversation()) {
        Stop("the conversation is over");
        if (!start) sNeedRelease = false;
        return;
    }
    if (sSkipping) {
        if (AtQuestion()) {
            Stop("a question");
            return;
        }
        if (sRead++ % 8 == 0) *buttons |= kA;   // (a press one read in eight: the game sees a press on the change)
        return;
    }
    if (start && !sNeedRelease) {
        if (sHold == 0) sHoldFrom = Retraces();
        sHold = (int)(Retraces() - sHoldFrom) + 1;
        if (sHold >= PORT_DIALOG_SKIP_HOLD) {
            sSkipping = true;
            sRead = 0;
            sHold = 0;
            Port_Log("conversation skip: Start held 1.5 s, skipping to the next question");
            if (AtQuestion()) Stop("a question");   // (already at one: nothing to skip)
        }
    } else sHold = 0;
}

int Port_DialogSkipRetraces() {
    return sSkipping ? 8 : 1;
}

bool Port_DialogSkipping() {
    return sSkipping;
}

Gfx* Port_DialogSkipDraw(Gfx* g) {
    if (!InConversation() || gGlobals.screenFadeMode != ScreenFade_None) return g;
    if (!sSkipping && sHold < kShowAfter) return g;
    char text[40];
    snprintf(text, sizeof text, "%s", sSkipping ? "SKIPPING TO THE NEXT CHOICE" : "HOLD START TO SKIP");
    float fill = sSkipping ? 1.0f : (float)(sHold - kShowAfter) / (PORT_DIALOG_SKIP_HOLD - kShowAfter);
    const int x0 = 90, x1 = 230, y0 = 12, y1 = 36, barY0 = 29, barY1 = 32;
    g = Port_ShadowPlate(g, x0, y0, x1, y1, 220);   // (U69: the game's ragged shadow, not a box)
    g = DrawRectangle(g, x0 + 8, barY0, x1 - 8, barY1, 60, 60, 60, 255);   // (U63: grey and white, was purple)
    int fillX = x0 + 8 + (int)((x1 - x0 - 16) * fill);
    if (fillX > x0 + 8) g = DrawRectangle(g, x0 + 8, barY0, fillX, barY1, 225, 225, 225, 255);
    if (font_pointer) {
        int w = Font::GetWidthScaled(font_pointer, text, 1.0f);
        int x = 160 - w / 2;
        font_pointer->col.R = 200;
        font_pointer->col.G = 200;
        font_pointer->col.B = 200;
        font_pointer->col.A = 255;
        Font::PrintMain(font_pointer, &g, text, x, y0 + 2, 0, 320, 0, 0, 320, 240, 1.0f, 1.0f);
    }
    return g;
}
