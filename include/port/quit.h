// PORT: Quit Game (stage S9, Jeremy 2026-11-01: "there is no quit button either which is odd"). The N64 had a power
// switch; a PC game needs a way out. A "Quit Game" entry ends the title's start menu and the pause menu's list (on
// the map and in battle); it asks first in the game's own choice box ("Quit the game?", Quit / Stay; B is Stay; in a
// game: "Anything since your last save is lost."). Quit asks the program to close: the main loop (port/main.cpp)
// leaves after the frame and shuts down as closing the window does (saves are written before their calls return,
// so nothing is cut short). In a script run the request is logged and counted, not acted on (`expect quit <n>`).
#pragma once

#include "typedefs.h"

void Port_QuitAsk(bool inGame);   // open the box (inGame: the pause menu's text)
// (the title's A / Start handlers: the box was just opened by this choice; they return NULL then, as the pause menu
// does: a widget returned to the title's input loop is freed by the box's free function, the title screen itself)
bool Port_QuitJustAsked();
bool Port_QuitTake();             // the main loop: a quit was asked for since the last call (never in a script)
int Port_QuitCount();             // quits asked for (scripts)
