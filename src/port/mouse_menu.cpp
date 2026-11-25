// PORT (U45, Q48): the mouse in menus (port/mouse_menu.h).
#include "port/mouse_menu.h"
#include "port/pad.h"
#include "port/picture.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/script.h"
#include "globals.h"
#include "audio/SFX.h"
#include "dialogue/dialoug.h"
#include "ui/widgets/WidgetScrollMenu.h"
#include "ui/widgets/optionsMenu.h"
#include <cstdlib>
#include <deque>
#include <mutex>
#include <vector>

namespace {

struct Target {
    u8 kind;
    BaseWidget* widget;
    int index;
    float x0, y0, x1, y1;
    int modalGroup;   // 0: none; else the modal widget's number this frame
};

std::mutex sLock;   // (the pointer is set by the program's loop, the press read by the controller's)
float sX = -1000.0f, sY = -1000.0f;
float sWheel = 0.0f;
u32 sLeftPresses = 0;
std::deque<u16> sQueue;
bool sReleaseNext = false;
bool sShown = false;
bool sHeldReal = false, sHeldScript = false;   // (U46a)

// the game's frame only (drawing and Port_MouseFrameDone)
std::vector<Target> sBuilding;
int sModalDepth = 0, sModalCount = 0, sModalCurrent = 0;
float sLastX = -1000.0f, sLastY = -1000.0f;
// (U46a) a slider dragged: the page and its line, while the button stays down after a press on its bar
BaseWidget* sDragWidget = nullptr;
int sDragLine = -1;
u32 sLeftDone = 0;
bool sEnabled = true;
bool sScriptUsed = false;   // (a script's run: off until its first `mouse` line, so the other scripts and their sounds are as before)
void (*sSaver)(bool) = nullptr;

const u16 kA = 0x8000, kDUp = 0x0800, kDDown = 0x0400, kDRight = 0x0100, kCLeft = 0x0002, kCRight = 0x0001;

int Pick(const std::vector<Target>& t, float x, float y) {
    int top = 0;
    for (const Target& e : t)
        if (e.modalGroup > top) top = e.modalGroup;
    for (int i = (int)t.size() - 1; i >= 0; i--) {
        const Target& e = t[i];
        if (top && e.modalGroup != top) continue;
        if (x >= e.x0 && x < e.x1 && y >= e.y0 && y < e.y1) return i;
    }
    return -1;
}
bool AnyTarget(const std::vector<Target>& t) {
    return !t.empty();
}

// Highlight the target's entry; the button a click then presses
u16 Apply(const Target& e, bool click) {
    switch (e.kind) {
        case PORT_MOUSE_LIST:
        case PORT_MOUSE_COMBAT_LIST: {
            WSMSub* sub = (WSMSub*)e.widget->substruct;
            if (sub && e.index < sub->numChoices) sub->highlight = (u16)e.index;
            return kA;
        }
        case PORT_MOUSE_OPTION_LINE: {
            WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
            page->PortMouseSelect((u8)e.index);
            return click ? page->PortMouseButton((u8)e.index) : 0;
        }
        case PORT_MOUSE_OPTION_ARROW:
            return e.index < 0 ? kCLeft : kCRight;
        case PORT_MOUSE_OPTION_SLIDER:   // (U46a: set by the drag, Port_MouseFrameDone; pointing at it chooses its line)
            ((WidgetOptionsConfig*)e.widget)->PortMouseSelect((u8)e.index);
            return 0;
    }
    return 0;
}

}  // namespace

void Port_MouseScriptUse() { sScriptUsed = true; }

void Port_MouseTarget(u8 kind, BaseWidget* widget, int index, float x0, float y0, float x1, float y1) {
    if (!sEnabled || x1 <= x0 || y1 <= y0) return;
    float shift = Port_PictureSideShift();
    sBuilding.push_back({kind, widget, index, x0 + shift, y0, x1 + shift, y1, sModalDepth > 0 ? sModalCurrent : 0});
}

void Port_MouseTargetList(BaseWidget* w, bool combat) {
    if (!sEnabled || !w || !w->substruct) return;
    WSMSub* sub = (WSMSub*)w->substruct;
    if (!sub->items || sub->numChoices == 0) return;
    // (a list whose highlight doesn't pulse isn't the one the buttons move: a shop's other side, an empty trainer)
    if (!combat && sub->reds[0] == sub->reds[1] && sub->greens[0] == sub->greens[1] && sub->blues[0] == sub->blues[1] &&
        sub->alphas[0] == sub->alphas[1])
        return;
    for (int i = 0; i < sub->numChoices; i++) {
        BaseWidget* e = sub->items[i];
        if (!e) continue;
        float x0 = e->posX, y0 = e->posY, x1 = e->posX + e->GetWidth(), y1 = e->posY + e->GetHeight();
        // within the list's own bounds (the entries scrolled out of view aren't drawn)
        if (y0 < w->boundY0) y0 = w->boundY0;
        if (y1 > w->boundY1) y1 = w->boundY1;
        if (x0 < w->boundX0) x0 = w->boundX0;
        if (x1 > w->boundX1) x1 = w->boundX1;
        Port_MouseTarget(combat ? PORT_MOUSE_COMBAT_LIST : PORT_MOUSE_LIST, w, i, x0, y0, x1, y1);
    }
}

void Port_MouseModalBegin() {
    if (sModalDepth++ == 0) sModalCurrent = ++sModalCount;
}
void Port_MouseModalEnd() {
    if (sModalDepth > 0) sModalDepth--;
}

void Port_MouseFrameDone() {
    std::vector<Target> targets;
    targets.swap(sBuilding);
    sModalDepth = 0;
    sModalCount = 0;
    float x, y, wheel;
    u32 presses;
    bool held;
    {
        std::lock_guard<std::mutex> g(sLock);
        x = sX;
        y = sY;
        wheel = sWheel;
        sWheel = 0.0f;
        presses = sLeftPresses;
        held = sHeldReal || sHeldScript;
    }
    bool enabled = sEnabled && (sScriptUsed || !Port_ScriptActive());
    bool shown = enabled && AnyTarget(targets) && !Port_PadFreeWalking();
    // AMANN_MOUSE_LOG=1: the targets, each time their number changes (to find a script's coordinates)
    static const bool kLog = getenv("AMANN_MOUSE_LOG") != nullptr;
    static size_t lastCount = 0;
    if (kLog && targets.size() != lastCount) {
        lastCount = targets.size();
        for (const Target& e : targets)
            Port_Log("mouse: target kind %d entry %d modal %d (%.0f, %.0f)-(%.0f, %.0f)", e.kind, e.index, e.modalGroup,
                     e.x0, e.y0, e.x1, e.y1);
    }
    if (shown != sShown) {
        Port_Log("mouse: the pointer %s (%d targets)", shown ? "shown" : "hidden", (int)targets.size());
        // a conversation's answers: a chirp with the pointer, so the choice is cued
        if (shown && isDialougeMode()) PlayAudioSound(&gGlobals.SFXStruct, BORG12_CursorChirp, 0, 1.0, 30, 0);
    }
    std::vector<u16> queue;
    if (shown) {
        int hit = Pick(targets, x, y);
        // (U45c) the options page's arrows light up while the pointer is on one, moved or not
        for (const Target& e : targets)
            if (e.kind == PORT_MOUSE_OPTION_ARROW) {
                s8 side = hit >= 0 && targets[hit].kind == PORT_MOUSE_OPTION_ARROW && targets[hit].widget == e.widget
                              ? (s8)targets[hit].index : 0;
                WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
                if (page->portArrowHover != side) page->PortMouseArrowHover(side);
            }
        float dx = x - sLastX, dy = y - sLastY;
        bool moved = dx >= 0.5f || dx <= -0.5f || dy >= 0.5f || dy <= -0.5f;
        if (hit >= 0 && moved) Apply(targets[hit], false);
        // (U46a) a slider: a press on its bar starts a drag; while the button is down the volume follows the pointer
        // (on or off the bar), the line found again each frame (the page may have closed)
        if (sDragWidget) {
            const Target* bar = nullptr;
            for (const Target& e : targets)
                if (e.kind == PORT_MOUSE_OPTION_SLIDER && e.widget == sDragWidget && e.index == sDragLine) bar = &e;
            if (!bar || !held) {
                if (bar) Port_Log("mouse: slider %d let go", sDragLine);
                sDragWidget = nullptr;
                sDragLine = -1;
            } else {
                ((WidgetOptionsConfig*)bar->widget)->PortMouseSlider((u8)bar->index, Port_MouseSliderValue(bar->x0, bar->x1 - bar->x0, x));
            }
        }
        for (; sLeftDone != presses; sLeftDone++) {
            if (hit < 0) continue;   // (empty space: nothing)
            if (targets[hit].kind == PORT_MOUSE_OPTION_SLIDER) {
                const Target& e = targets[hit];
                sDragWidget = e.widget;
                sDragLine = e.index;
                WidgetOptionsConfig* page = (WidgetOptionsConfig*)e.widget;
                page->PortMouseSelect((u8)e.index);
                page->PortMouseSlider((u8)e.index, Port_MouseSliderValue(e.x0, e.x1 - e.x0, x));
                Port_Log("mouse: slider %d pressed at (%.0f, %.0f)", e.index, x, y);
                continue;
            }
            u16 button = Apply(targets[hit], true);
            Port_Log("mouse: click on entry %d (kind %d) at (%.0f, %.0f)", targets[hit].index, targets[hit].kind, x, y);
            if (button) queue.push_back(button);
        }
        int steps = (int)wheel;
        if (steps > 5) steps = 5;
        if (steps < -5) steps = -5;
        for (int i = 0; i < std::abs(steps); i++) queue.push_back(steps > 0 ? kDUp : kDDown);
    } else {
        sLeftDone = presses;   // (the plain click: A while held, Port_PadMouseButtons)
        sDragWidget = nullptr;
        sDragLine = -1;
    }
    sLastX = x;
    sLastY = y;
    std::lock_guard<std::mutex> g(sLock);
    sShown = shown;
    for (u16 b : queue) sQueue.push_back(b);
}

void Port_MouseSetPointer(float x, float y) {
    std::lock_guard<std::mutex> g(sLock);
    sX = x;
    sY = y;
}
void Port_MouseAddWheel(float notches) {
    std::lock_guard<std::mutex> g(sLock);
    sWheel += notches;
}
void Port_MouseLeftPress() {
    std::lock_guard<std::mutex> g(sLock);
    sLeftPresses++;
}
void Port_MouseSetLeftHeld(bool held) {
    std::lock_guard<std::mutex> g(sLock);
    sHeldReal = held;
}
void Port_MouseScriptLeftHeld(bool held) {
    std::lock_guard<std::mutex> g(sLock);
    sHeldScript = held;
}
float Port_MouseSliderValue(float x0, float w, float x) {
    if (w <= 0.0f) return 0.0f;
    float v = (x - x0) / w;
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return (int)(v * 100.0f + 0.5f) / 100.0f;
}
u32 Port_MouseLeftPresses() {
    std::lock_guard<std::mutex> g(sLock);
    return sLeftPresses;
}
void Port_MouseWindowToGame(int wx, int wy, int width, int height, float* gx, float* gy) {
    if (height <= 0) height = SCREEN_HEIGHT;
    float scale = (float)height / SCREEN_HEIGHT;
    float left = (width - SCREEN_WIDTH * scale) / 2.0f;
    *gx = (wx - left) / scale;
    *gy = wy / scale;
}

bool Port_MouseMenuShown() {
    std::lock_guard<std::mutex> g(sLock);
    return sShown;
}
u16 Port_MouseMenuButtons() {
    std::lock_guard<std::mutex> g(sLock);
    if (sReleaseNext) {
        sReleaseNext = false;
        return 0;
    }
    if (sQueue.empty()) return 0;
    u16 b = sQueue.front();
    sQueue.pop_front();
    sReleaseNext = true;
    return b;
}

bool Port_MouseMenuEnabled() { return sEnabled; }
void Port_MouseMenuSetEnabled(bool on) { sEnabled = on; }
const char* Port_MouseMenuOptionText() { return sEnabled ? "MOUSE IN MENUS: ON" : "MOUSE IN MENUS: OFF"; }
void Port_MouseMenuOptionFlip() {
    sEnabled = !sEnabled;
    if (sSaver) sSaver(sEnabled);
    Port_Log("options: mouse in menus %s", sEnabled ? "on" : "off");
}
void Port_MouseMenuSetSaver(void (*saver)(bool)) { sSaver = saver; }

int Port_MouseTestPick(const Port_MouseTestTarget* t, int count, float x, float y) {
    std::vector<Target> v;
    for (int i = 0; i < count; i++) v.push_back({0, nullptr, i, t[i].x0, t[i].y0, t[i].x1, t[i].y1, t[i].modalGroup});
    return Pick(v, x, y);
}
