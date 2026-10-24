// The port's debug window (stage A4 M4): a small read-only ImGui panel over the game, toggled with F2. Code:
// port/debug_window.cpp. While nothing is drawn (until A5) it is the one thing on screen that shows the game running.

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
};
void Port_DebugSetFrame(const PortDebugFrame& frame);

// The window, to add to libultraship's GUI (Gui::AddGuiWindow). Its visibility is saved in the CVar
// gWindows.GwerniaDebug (shown the first time).
std::shared_ptr<Ship::GuiWindow> Port_MakeDebugWindow(std::shared_ptr<Ship::ConsoleVariable> cvars,
                                                      std::shared_ptr<Ship::Window> window);
