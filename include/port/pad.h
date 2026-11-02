// PORT: the pad beyond the N64's (stage I). libultraship turns the keyboard and the gamepad into an N64 pad
// (its ControlDeck, with the game's own default mapping: port/main.cpp); this is what the game's input code hands
// the port from it each read, for the actions the N64 pad had no place for:
//   - the camera stick: the gamepad's right stick (OSContPad's right_stick_x/y, which libultraship fills). In the
//     world it turns and tilts the camera as R + the stick does, without stopping the walk (ActorMove.cpp).
//   - the Sprint button: an extra button bit libultraship maps like the N64 ones (the left stick's click, Shift on
//     the keyboard); a press toggles sprinting (port/sprint.h).
//   - the right stick as the C buttons (stage P1, 2026-11-02, Jeremy: in battle the stick both turned the camera and
//     pressed C, opening the spells menu): the pad layout no longer maps the stick to the C buttons; the port makes
//     the C presses from it here, by where the player is. Menus, the title, shops, conversations: the stick is the C
//     buttons. Walking free: the camera only (the map reads no C button). In battle: the camera, and with the stick
//     pressed in (the R-stick button, R3) the C buttons, the camera held still. The keyboard's I/J/K/L and the pad's
//     Y / X (C-up / C-down) are C buttons everywhere, as before.
// Scripts: `camera <x> <y>` holds the camera stick (port/script.h). Code: src/port/pad.cpp.
#pragma once

#include "typedefs.h"

#define PORT_BTN_SPRINT 0x0040   // a free bit of the N64 button word (0x0080 and 0x0040 are unused by the N64)
#define PORT_BTN_RSTICK 0x0080   // (P1) the right stick pressed in: in battle the stick is the C buttons while held

// Each read of port 1 (Controller::ReadInput): the camera stick -1..1 (0 inside a small dead zone) and the extra
// buttons' bits; a Sprint press toggles sprinting here. Returns the C buttons the right stick presses now (P1; the
// caller adds them to the pad's word), and holds the camera still while the stick is the C buttons in battle.
u16 Port_PadRead(float cameraX, float cameraY, u32 buttons);
bool Port_PadStickIsC();     // (P1) the right stick is the C buttons on this read (the camera ignores it)
// The mouse (layout 3, 2026-10-30; the program's loop, port/main.cpp, each frame): the right button is C-down (an
// item's details, the skills menu in combat), the left button A except while walking free (menus, conversations,
// combat); `look` (walking free: the program captures the mouse then) makes the mouse's movement (pixels since the
// last frame) turn and tilt the camera, as the camera stick does.
void Port_PadSetMouse(bool leftButton, bool rightButton, bool look, int dx, int dy);
u16 Port_PadMouseButtons();   // the N64 bits the mouse holds (Controller.cpp adds them to port 1)
bool Port_PadFreeWalking();   // on the map, no menu, conversation or fade: the mouse turns the camera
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
void Port_PadBindBegin(u8 action);               // listening starts once every button is up (the A that chose it)
void Port_PadBindTick();                         // each frame while listening or restoring (the options page's Tick)
bool Port_PadBinding();                          // listening, or restoring the defaults: the pad is not a command now
bool Port_PadBindFinished();                     // the listening or the restoring ended since the last call
void Port_PadBindDefaults();                     // start restoring (a step a frame: a save per mapping is slow on Windows)
// (the program side)
int Port_PadBindListen(u16 bit);                 // poll: 1 a press was bound to the bit (kept apart until Keep), 0 not yet,
                                                 // 2 cancelled (the pad's View button or Escape; never bound)
void Port_PadBindKeep(u16 bit);                  // keep the press bound: the bit's other bindings on that device go
void Port_PadBindUndo(u16 bit);                  // drop the press bound (a stale one)
void Port_PadBindingText(u16 bit, char* out, int size);   // the bit's bindings as text
int Port_PadLayoutDefaultsStep(int step);        // one step of port 1 back to the defaults: 1 more to do, 0 done
