// PORT: the pad beyond the N64's (stage I): see port/pad.h.
#include "port/pad.h"
#include "port/sprint.h"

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
    if (pressed & PORT_BTN_SPRINT) Port_SprintToggle();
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
