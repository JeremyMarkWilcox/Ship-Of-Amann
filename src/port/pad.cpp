// PORT: the pad beyond the N64's (stage I): see port/pad.h.
#include "port/pad.h"
#include "port/button_icons.h"   // (U50, Q61)
#include "port/sprint.h"
#include "port/port_log.h"
#include "port/boot.h"
#include "port/controls_help.h"
#include "globals.h"
#include "game/game.h"
#include "dialogue/dialoug.h"   // (U35: isDialougeMode)
#include "port/mouse_menu.h"   // (U45)
#include <cstring>

namespace {
float sCamX = 0.0f, sCamY = 0.0f;
u32 sButtons = 0;
const float kDeadZone = 0.15f;
bool sMouseLeft = false, sMouseRight = false, sMouseLook = false;
u32 sMouseRightPresses = 0, sMouseRightAt = 0;   // (Q41)
bool sMouseLeftClick = false;   // (2026-12-22) this press is a click (or nothing), not A, until it is let go
int sMouseLeftRest = 0;         // frames in which a new press does nothing (Port_PadMouseLeftRest)
float sMouseDX = 0.0f, sMouseDY = 0.0f;   // (pixels not yet handed to the camera)
const float kMouseX = 0.04f, kMouseY = 0.045f;   // (a pixel as a part of the camera stick's full push; up/down 0.03 at first: Jeremy, "a little more quickly")
// (P1) the right stick as the C buttons: pressed past kStickCOn, kept until back inside kStickCOff (no flicker at
// the edge; libultraship's own axis-to-button mapping, which this replaces, pressed at 25 percent)
const float kStickCOn = 0.3f, kStickCOff = 0.2f;
u16 sStickC = 0;
bool sStickIsC = false;
u16 StickAxisC(float v, u16 minusBit, u16 plusBit) {
    float on = kStickCOn;
    if ((v > 0.0f && (sStickC & plusBit)) || (v < 0.0f && (sStickC & minusBit))) on = kStickCOff;
    if (v > on) return plusBit;
    if (v < -on) return minusBit;
    return 0;
}
} // namespace

u16 Port_PadRead(float cameraX, float cameraY, u32 buttons) {
    // (P1) where the stick is the C buttons: in battle only with the stick pressed in; walking free never (it is the
    // camera there, and the map reads no C button); everywhere else (menus, conversations, shops, the title) always
    bool battle = Port_GameBooted() && gGlobals.gameStateA == GameStateA_Combat;
    if (battle) sStickIsC = (buttons & PORT_BTN_RSTICK) != 0;
    else sStickIsC = !Port_PadFreeWalking();
    u16 stickC = 0;
    if (sStickIsC && !Port_PadBinding()) {   // (not while the Controls page listens for a press)
        stickC = StickAxisC(cameraX, 0x0002, 0x0001)      // C-left, C-right
               | StickAxisC(cameraY, 0x0004, 0x0008);     // C-down, C-up (the stick's up is plus)
    }
    sStickC = stickC;
    float push = cameraX * cameraX + cameraY * cameraY;
    if (push < kDeadZone * kDeadZone || (battle && sStickIsC)) cameraX = cameraY = 0.0f;   // (P1: still while it is C)
    sCamX = cameraX > 1.0f ? 1.0f : cameraX < -1.0f ? -1.0f : cameraX;
    sCamY = cameraY > 1.0f ? 1.0f : cameraY < -1.0f ? -1.0f : cameraY;
    if (sMouseLook && Port_ControlsOpenPage() < 0) {   // (layout 3: the mouse adds its movement, once; S11: not under the pop-up)
        float mx = sMouseDX * kMouseX, my = -sMouseDY * kMouseY;
        sCamX += mx > 6.0f ? 6.0f : mx < -6.0f ? -6.0f : mx;
        sCamY += my > 6.0f ? 6.0f : my < -6.0f ? -6.0f : my;
    }
    sMouseDX = sMouseDY = 0.0f;
    u32 pressed = buttons & ~sButtons;
    sButtons = buttons;
    if ((pressed & PORT_BTN_SPRINT) && !Port_PadBinding()) Port_SprintToggle();
    return stickC;
}
bool Port_PadStickIsC() {
    return sStickIsC;
}
float Port_PadCameraX() {
    return sCamX;
}
float Port_PadCameraY() {
    return sCamY;
}
bool Port_PadCameraHeld() {
    return sCamX != 0.0f || sCamY != 0.0f || sMouseLook;   // (the mouse held still holds the camera where it is)
}
void Port_PadSetMouse(bool leftButton, bool rightButton, bool look, int dx, int dy) {
    if (sMouseLeftRest > 0) sMouseLeftRest--;
    if (leftButton && !sMouseLeft) {   // (U45: a click, for the menus; before sMouseLeft takes the new state)
        bool up = Port_MouseMenuShown();
        if (up && sMouseLeftRest == 0) Port_MouseLeftPress();
        sMouseLeftClick = up || sMouseLeftRest > 0;
    }
    sMouseLeft = leftButton;
    Port_MouseSetLeftHeld(leftButton);   // (U46a: a slider's drag)
    if (rightButton && !sMouseRight) {   // (Q41: a press)
        sMouseRightPresses++;
        sMouseRightAt = gGlobals.ticker;
    }
    sMouseRight = rightButton;
    sMouseLook = look;
    sMouseDX += (float)dx;
    sMouseDY += (float)dy;
}
void Port_PadMouseLeftRest() { sMouseLeftRest = 20; }
bool Port_PadMouseRightDown() { return sMouseRight; }
u32 Port_PadMouseRightPresses() { return sMouseRightPresses; }
u32 Port_PadMouseRightPressedAt() { return sMouseRightAt; }
u16 Port_PadMouseButtons() {
    u16 bits = sMouseRight ? 0x0004 : 0;               // C-down
    // A (conversations, combat), as before, unless the pointer is up for a menu (U45: then a click chooses the entry
    // it is on, and a click on empty space does nothing)
    // (U75, B107, Jeremy 2026-11-28: "Left clk should open chests like x does": walking free too)
    if (sMouseLeft && !sMouseLeftClick && !Port_MouseMenuShown()) bits |= 0x8000;
    bits |= Port_MouseMenuButtons();   // (U45: a click's or the wheel's press, one read each)
    return bits;
}
namespace { u32 sRoomCameraArrival = 0; bool sRoomCameraArrived = false; }   // U35
void Port_PadRoomCameraArrival() {
    sRoomCameraArrival = gGlobals.ticker;
    sRoomCameraArrived = true;
}
bool Port_PadRoomCamerasOff() {   // U35
    // the first second after an arrival (a map's start, a door): as shipped, so the room places the camera (a map can
    // start with the camera on the player: after the goblin ambush, Oriana's hut; with no room camera the next talk's
    // camera stopped the game, "Focus, and Camera at same Spot!")
    if (sRoomCameraArrived && gGlobals.ticker - sRoomCameraArrival < 120) return false;
    return Port_GameBooted() && gGlobals.gameStateA == GameStateA_1 && !isDialougeMode() &&
           gGlobals.scene.scriptcamera.counter1 == 0;
}

bool Port_PadFreeWalking() {
    return Port_GameBooted() && gGlobals.gameStateA == GameStateA_1 && gGlobals.playerCharStruct.gameStateB == GameStateB_3 &&
           gGlobals.screenFadeMode == ScreenFade_None && !isPaused();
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
            Port_ButtonIconsDirty();   // PORT (U50, Q61): the names again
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
        Port_ButtonIconsDirty();   // PORT (U50, Q61): the names again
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
