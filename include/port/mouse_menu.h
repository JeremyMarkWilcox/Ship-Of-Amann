// PORT (U45, tracker Q48): the mouse in menus. While a menu is on screen the pointer shows; pointing at an entry
// highlights it (only when the pointer moves, so the D-pad and the stick keep their own way), a left click on an entry
// chooses it (the entry highlighted, then one press of the button that list takes: A, or Right on an options toggle),
// a left click on empty space does nothing, the wheel steps the list (D-pad up / down). Walking, in conversations
// (a click moves the talk on, as before) and in battle outside its menus the pointer hides and a left click is A as
// before. A conversation's answers are a menu: the pointer shows for them, with a chirp. MOUSE IN MENUS (Options,
// Controls; on by default): whether the pointer stays in menus while a pad is in use (U85, Jeremy: "simply a setting
// to show the mouse WHEN the gamepad is on. It shouldn't do anything if there is no gamepad"); off, it hides while the
// pad is the device in use and comes back when the mouse moves. With the mouse and keyboard the menus always take it.
// (2026-12-22) A battle's held menus (the right button or K, C-down: the spells and skills; C-up: the items) open while
// the button is down and letting it go picks the entry highlighted, as shipped. A left click picks at once, the button
// still down: the entry it is on, or, when the keys or the wheel moved the highlight since the pointer last moved, the
// one they left it on, wherever the pointer rests.
// (B133) The pointer coming back after a second or more hidden is put in the middle of the picture, or on the entry
// highlighted in a battle's held menu (port/main.cpp); that doesn't count as pointing at what is there.
//
// How: every list drawn this frame registers its entries' rectangles (WidgetScrollMenu and the battle's
// WidgetCombatScrollMenu entries, the options page's lines and its page arrows), in the game's screen pixels with the
// side scope's shift; when the frame's display list ends (Graphics::EndList, still in the game's frame, so the widgets
// are alive) the topmost target under the pointer gets the hover or the click, and the press waits for the controller
// read (Port_PadMouseButtons). A scroll menu whose highlight doesn't pulse (both colours the same: a shop's other list,
// a trainer with nothing to teach) isn't a target. A question box and the options page are modal: while one is drawn
// only the last one's targets count. Code: src/port/mouse_menu.cpp.

#pragma once

#include "typedefs.h"

class BaseWidget;
class WidgetDollMenu;

enum Port_MouseKind : u8 {
    PORT_MOUSE_LIST, PORT_MOUSE_COMBAT_LIST, PORT_MOUSE_OPTION_LINE, PORT_MOUSE_OPTION_ARROW,
    PORT_MOUSE_OPTION_SLIDER,   // (U46a) a volume bar: a press sets the volume where it is, held it drags
    PORT_MOUSE_FAST_LIST,       // (U46b) a WidgetFastScrollMenu's entry: the party pages', shops' and trainers' lists
    PORT_MOUSE_FAST_OTHER,      // (U46b) an entry of the list beside the one the buttons move (a shop's other side,
                                //        the member's own list at a trainer): a click goes to it
    PORT_MOUSE_PARTY,           // (U46c) the party page: a portrait (index 0-3: the member), a doll slot (100 + slot),
                                //        the shown list's title (200: the next list), the page arrows (300 left, 301 right)
    PORT_MOUSE_CALENDAR,        // (U46d) the calendar page's choices: CAMP (0), HUNT (1), JOURNAL (2); the widget: the page
    PORT_MOUSE_PAGE_ARROW,      // (U46d) a pause page's arrow picture (-1: the page left, L; +1: right, R), lit under the pointer
    PORT_MOUSE_BATTLE_FIGHTER,  // (U46e) a fighter who may be chosen (index: the combat entity); src/port/mouse_battle.cpp
    PORT_MOUSE_BATTLE_GROUND,   // (U46e) an area spell's aim: the ground under the pointer
    PORT_MOUSE_OPTION_ALL,      // (Q65) the enhancement pages' ALL line: a click is C-UP; lit under the pointer
    PORT_MOUSE_NAME_KEY,        // (B95) the name entry's keys (index: the key): pointing selects it, a click is A
    PORT_MOUSE_BACK,            // (U62, U64) the BACK button in the window's bottom-left corner: a click is B
    PORT_MOUSE_BUTTON,          // (U65) a click presses the button in `index` (the N64's bits): the save page's More Files
};

// Drawing: a target (x0, y0, x1, y1 in the game's screen pixels, before the side scope's shift, which is added here)
void Port_MouseTarget(u8 kind, BaseWidget* widget, int index, float x0, float y0, float x1, float y1);
void Port_MouseTargetList(BaseWidget* scrollMenu, bool combat);   // a scroll menu's visible entries (if it pulses)
void Port_MouseTargetFastList(BaseWidget* fastScrollMenu);         // (U46b) a WidgetFastScrollMenu's visible entries
void Port_MouseTargetDollMenu(WidgetDollMenu* doll);   // (U46c) the party page's portraits, doll, list title, page arrows
// A modal widget's drawing (a question box, the options page): its targets and its children's are the frame's only ones
bool Port_MouseIsLit(BaseWidget* picture);   // (U46d) the picture is lit under the pointer (drawn only then: the calendar's arrow)
void Port_MouseModalBegin();
void Port_MouseModalEnd();
// (U60) The pause menu's pages that aren't the one shown (and every page while they slide): their drawing adds no
// targets. Their widgets aren't all moved with the page (the calendar's arrow isn't linked, the options page's list
// is unlinked while a setting page is open), so they stood over the party page: its list, its page arrows.
void Port_MouseTargetsOff(bool off);
// (U63) A press of `button` (the N64's bits) at the next controller read, as a click's: the options pages' BACK row
// presses B, so each page goes back the way its B does.
void Port_MousePressButton(u16 button);
// (U64, Jeremy 2026-11-27: "a physical button in the same location where it works everywhere") BACK, white on a
// dark plate, yellow under the pointer, in the window's bottom-left corner (the left margin when wide) on every menu
// the pointer is up for, but where B does nothing (the title's first menus, a conversation's answers): a click is B,
// so each screen goes back as its B does. Drawn after the menus (WidgetHandler::Render, once a frame: U65, in the
// widgets' 2D state; at the frame's very end its plate came out white), its target taken with any modal box's. The
// mouse's side button (back) and Escape press B on those menus too (port/debug_window.cpp).
Gfx* Port_MouseBackDraw(Gfx* g);
bool Port_MouseBackShown();   // BACK was drawn last frame (the side button and Escape go by it)
// The frame's display list ends (Graphics::EndList): pick, hover, click
void Port_MouseFrameDone();

// The pointer, from the program (main thread) or a script: the game's screen pixels (-1000: none), the wheel's notches
// since the last call (+ up), the left button's presses so far
void Port_MouseSetPointer(float x, float y);
void Port_MousePlaced();   // (B133) the program just moved the pointer itself: no move of the player's (nothing highlighted by it)
void Port_MouseHome(float* x, float* y);   // (B133) where the pointer is put when it comes back (the game's screen pixels)
void Port_MouseAddWheel(float notches);
void Port_MouseLeftPress();
// (U46a) the left button held: the program's (the real button) and a script's (`mouse <x> <y> hold` / `release`)
void Port_MouseSetLeftHeld(bool held);
void Port_MouseScriptLeftHeld(bool held);
u32 Port_MouseLeftPresses();   // (the data check: the presses counted so far)
// The window's pixel to the game's screen pixels (the 4:3 centre, the window as high as the screen's 240 lines)
void Port_MouseWindowToGame(int wx, int wy, int width, int height, float* gx, float* gy);
void Port_MouseGameToWindow(float gx, float gy, int width, int height, int* wx, int* wy);   // (B133) and back

void Port_MouseScriptUse();      // a script's `mouse` line: the mouse in menus on for the run (scripts start without it)
bool Port_MouseMenuShown();     // a menu takes the mouse (a menu is on screen, not walking)
u16 Port_MouseMenuButtons();    // the controller read's queued press (one read pressed, the next released)
bool Port_MouseBattleMenuPick();   // (2026-12-22) a left click picked in a battle's held menu since the last call: close it

// The setting (MOUSE IN MENUS): the pointer stays in menus while a pad is in use (U85); on unless the CVar says no
bool Port_MouseMenuEnabled();
void Port_MouseMenuSetEnabled(bool on);
const char* Port_MouseMenuOptionText();
void Port_MouseMenuOptionFlip();
void Port_MouseMenuSetSaver(void (*saver)(bool));

// (U46e, src/port/mouse_battle.cpp) Battle targets: the zone engine's camera each frame; the fighters (or the ground)
// as targets while a target is chosen; what pointing / a click does; the projection (world -> the game's screen) and
// the ground under a screen point
struct SceneData;
struct vec3f;
void Port_MouseBattleCamera(SceneData* cameraScene, const vec3f* eye, const vec3f* aim);
void Port_MouseBattleTargets();
int Port_MouseBattleCursor();
// The battle camera holds still while the mouse aims (CombatCamera.cpp); the pad stepping the aim lets it go
bool Port_MouseBattleCameraHeld();
void Port_MouseBattleAimByPad();   // the script's condition `target`: the fighter being chosen (-1: not choosing)
// (2026-12-22) Once a frame, with the pointer: the stick or the keys moved an area spell's marker and the pointer has
// rested since, so it doesn't take the marker and a click casts where they left it
bool Port_MouseBattleKeysAim(float x, float y, bool placed);
int Port_MouseBattleMarker();   // the script's condition `marker`: the battle's marker as x * 100 + z (-1: no battle)
u16 Port_MouseBattleApply(u8 kind, int index, float x, float y, bool click);
bool Port_MouseProject(float x, float y, float z, float* sx, float* sy);
bool Port_MouseGroundAt(float sx, float sy, float groundY, float* gx, float* gz);

// For the data check: the pick among targets (the topmost containing the point; modal groups first), -1 for none
struct Port_MouseTestTarget { float x0, y0, x1, y1; int modalGroup; };
int Port_MouseTestPick(const Port_MouseTestTarget* targets, int count, float x, float y);
// (U46a) a slider's value at the pointer: the bar from x0, w wide; 0 to 1, in hundredths as the pad's steps
float Port_MouseSliderValue(float x0, float w, float x);
