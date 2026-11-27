// The port's debug window (stage A4 M4): a small read-only ImGui panel over the game, toggled with F2. Code:
// port/debug_window.cpp. Shown over the game's picture.

#pragma once

#include <memory>
#include "port/boot.h"

namespace Ship {
class ConsoleVariable;
class Window;
class GuiWindow;
} // namespace Ship

// What main.cpp knows each frame (the panel shows the latest).
struct PortDebugFrame {
    Port_GameStatus status;
    u32 retraces;
    u32 tasks;
    double rate;   // retraces a second, over the run
    u32 drawn;     // game frames drawn (port/gfx_draw.h)
    u32 dropped;   // game frames libultraship skipped
    u32 guiOnly;   // retraces with no game frame
};
void Port_DebugSetFrame(const PortDebugFrame& frame);

// The window, to add to libultraship's GUI (Gui::AddGuiWindow). Hidden at every start (U55); F2 shows and hides it
// (the CVar gWindows.AmannDebug follows it while the program runs).
std::shared_ptr<Ship::GuiWindow> Port_MakeDebugWindow(std::shared_ptr<Ship::ConsoleVariable> cvars,
                                                      std::shared_ptr<Ship::Window> window);
