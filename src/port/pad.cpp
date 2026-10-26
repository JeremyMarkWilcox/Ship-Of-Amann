// PORT: the pad beyond the N64's (stage I): see port/pad.h.
#include "port/pad.h"
#include "port/sprint.h"
#include "port/port_log.h"
#include <cstring>

namespace {
float sCamX = 0.0f, sCamY = 0.0f;
u32 sButtons = 0;
const float kDeadZone = 0.15f;
} // namespace

void Port_PadRead(float cameraX, float cameraY, u32 buttons) {
    float push = cameraX * cameraX + cameraY * cameraY;
    if (push < kDeadZone * kDeadZone) cameraX = cameraY = 0.0f;
    sCamX = cameraX > 1.0f ? 1.0f : cameraX < -1.0f ? -1.0f : cameraX;
    sCamY = cameraY > 1.0f ? 1.0f : cameraY < -1.0f ? -1.0f : cameraY;
    u32 pressed = buttons & ~sButtons;
    sButtons = buttons;
    if ((pressed & PORT_BTN_SPRINT) && !Port_PadBinding()) Port_SprintToggle();
}
float Port_PadCameraX() {
    return sCamX;
}
float Port_PadCameraY() {
    return sCamY;
}
bool Port_PadCameraHeld() {
    return sCamX != 0.0f || sCamY != 0.0f;
}

// Rebinding (stage I4)
namespace {
struct PadAction { const char* name; u16 bit; };
const PadAction kActions[PORT_PAD_ACTIONS] = {
    { "A", 0x8000 },      { "B", 0x4000 },       { "Z", 0x2000 },       { "START", 0x1000 },
    { "L", 0x0020 },      { "R", 0x0010 },
    { "C-UP", 0x0008 },   { "C-DOWN", 0x0004 },  { "C-LEFT", 0x0002 },  { "C-RIGHT", 0x0001 },
    { "D-UP", 0x0800 },   { "D-DOWN", 0x0400 },  { "D-LEFT", 0x0200 },  { "D-RIGHT", 0x0100 },
    { "SPRINT", PORT_BTN_SPRINT },
};
bool sBinding = false;
bool sBindArmed = false;    // every button up since the A that chose the line
bool sBindFinished = false;
u8 sBindAction = 0;
int sBindFrames = 0;
const int kBindTimeout = 300;   // five seconds
int sDefaultsStep = -1;         // restoring the defaults: the next step, -1 none
char sBindingText[64];
} // namespace

u8 Port_PadActionCount() {
    return PORT_PAD_ACTIONS;
}
const char* Port_PadActionName(u8 action) {
    return action < PORT_PAD_ACTIONS ? kActions[action].name : "?";
}
u16 Port_PadActionBit(u8 action) {
    return action < PORT_PAD_ACTIONS ? kActions[action].bit : 0;
}
const char* Port_PadActionBinding(u8 action) {
    sBindingText[0] = 0;
    if (action < PORT_PAD_ACTIONS) Port_PadBindingText(kActions[action].bit, sBindingText, sizeof(sBindingText));
    if (!sBindingText[0]) strcpy(sBindingText, "-");
    return sBindingText;
}
void Port_PadBindBegin(u8 action) {
    if (action >= PORT_PAD_ACTIONS || sDefaultsStep >= 0) return;
    sBinding = true;
    sBindArmed = false;
    sBindFinished = false;
    sBindAction = action;
    sBindFrames = 0;
    Port_Log("pad: listening for %s", kActions[action].name);
}
void Port_PadBindTick() {
    if (sDefaultsStep >= 0) {
        if (!Port_PadLayoutDefaultsStep(sDefaultsStep++)) {
            sDefaultsStep = -1;
            sBindFinished = true;
            Port_Log("pad: the layout back to the defaults");
        }
        return;
    }
    if (!sBinding) return;
    u16 bit = kActions[sBindAction].bit;
    if (!sBindArmed) {
        if (sButtons != 0) return;   // the press that chose the line is still down
        sBindArmed = true;
        // (a key pressed since an earlier listening ended binds at once: taken and dropped)
        if (Port_PadBindListen(bit)) {
            Port_PadBindUndo(bit);
            Port_Log("pad: a stale press dropped before listening");
        }
        return;
    }
    int got = Port_PadBindListen(bit);
    if (got == 2) {   // View or Escape: cancelled
        sBinding = false;
        sBindFinished = true;
        Port_Log("pad: listening for %s cancelled", kActions[sBindAction].name);
        return;
    }
    if (got == 1) {
        Port_PadBindKeep(bit);
        sBinding = false;
        sBindFinished = true;
        Port_Log("pad: %s bound to %s", kActions[sBindAction].name, Port_PadActionBinding(sBindAction));
        return;
    }
    if (++sBindFrames >= kBindTimeout) {
        sBinding = false;
        sBindFinished = true;
        Port_Log("pad: listening for %s timed out", kActions[sBindAction].name);
    }
}
bool Port_PadBinding() {
    return sBinding || sDefaultsStep >= 0;
}
bool Port_PadBindFinished() {
    bool f = sBindFinished;
    sBindFinished = false;
    return f;
}
void Port_PadBindDefaults() {
    if (sBinding) return;
    sDefaultsStep = 0;
    sBindFinished = false;
    Port_Log("pad: restoring the layout's defaults");
}
