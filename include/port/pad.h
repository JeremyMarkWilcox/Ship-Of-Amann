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

// Rebinding (stage I4): the Controls page lists the actions below with what they are bound to, and A on one listens
// for the next key or pad press (libultraship's "raw press" binding), for up to five seconds. The press replaces the
// action's binding on that device (the key or the pad button); the other device's stays. While listening, the
// widgets ignore the pad (BaseWidget::Control), so the press itself does nothing else. DEFAULTS restores the
// layout of port/main.cpp. The program side (libultraship) is port/pad_bind.cpp; the Linux harness has stand-ins.
#define PORT_PAD_ACTIONS 15
u8 Port_PadActionCount();
const char* Port_PadActionName(u8 action);       // "A", "B", "Z", ... "SPRINT"
u16 Port_PadActionBit(u8 action);                // the button bit
const char* Port_PadActionBinding(u8 action);    // "<pad button> / <key>" (a dash for none); a static string
void Port_PadBindBegin(u8 action);
void Port_PadBindTick();                         // each frame while listening (the options page's Tick)
bool Port_PadBinding();                          // listening now
bool Port_PadBindFinished();                     // the listening ended since the last call (bound, or timed out)
void Port_PadBindDefaults();
// (the program side)
int Port_PadBindListen(u16 bit);                 // poll: 1 a press was bound to the bit, 0 not yet
void Port_PadBindingText(u16 bit, char* out, int size);   // the bit's bindings as text
void Port_PadLayoutDefaults();                   // port 1 back to the defaults
