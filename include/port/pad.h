// PORT: the pad beyond the N64's (stage I). libultraship turns the keyboard and the gamepad into an N64 pad
// (its ControlDeck, with the game's own default mapping: port/main.cpp); this is what the game's input code hands
// the port from it each read, for the actions the N64 pad had no place for:
//   - the camera stick: the gamepad's right stick (OSContPad's right_stick_x/y, which libultraship fills). In the
//     world it turns and tilts the camera as R + the stick does, without stopping the walk (ActorMove.cpp).
//   - the Sprint button: an extra button bit libultraship maps like the N64 ones (the left stick's click, Shift on
//     the keyboard); a press toggles sprinting (port/sprint.h).
// Scripts: `camera <x> <y>` holds the camera stick (port/script.h). Code: src/port/pad.cpp.
#pragma once

#include "typedefs.h"

#define PORT_BTN_SPRINT 0x0040   // a free bit of the N64 button word (0x0080 and 0x0040 are unused by the N64)

// Each read of port 1 (Controller::ReadInput): the camera stick -1..1 (0 inside a small dead zone) and the extra
// buttons' bits; a Sprint press toggles sprinting here.
void Port_PadRead(float cameraX, float cameraY, u32 buttons);
float Port_PadCameraX();
float Port_PadCameraY();
bool Port_PadCameraHeld();   // the camera stick is pushed
