// Ship Of Amann: load the ROM, start libultraship, boot the game, then run it one retrace per frame until
// the window is closed. Each retrace the game builds a frame, which is drawn right away (port/gfx_draw.h; stage A5).
// Nothing is heard yet (A6). --check-data: port/check_data.cpp.
//
// libultraship 2.0.0.0 ("epoch 2") builds the engine as a tree of components under a Context.
// This adds the same components, in the same order, as Context::CreateDefaultInstance, but passes
// each one the components it depends on (the window needs Config and ConsoleVariable at Init, the
// control deck needs the window), which CreateDefaultInstance cannot do for a caller-made window.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "fast/Fast3dWindow.h"
#include "libultraship/bridge/UltraBridge.h"
#include "libultraship/controller/controldeck/ControlDeck.h"
#include <imgui.h>
#include <imgui_internal.h>   // (the input blocks' log: ImGui's active and hovered windows)
#include "libultraship/controller/controldevice/controller/mapping/ControllerDefaultMappings.h"
#include "ship/controller/controldevice/controller/Controller.h"
#include "ship/controller/controldevice/controller/ControllerButton.h"
#include "libultraship/libultra/gbi.h"
#include "ship/audio/Audio.h"
#include "ship/config/Config.h"
#include "ship/config/ConsoleVariable.h"
#include "ship/core/Context.h"
#include "ship/debug/Console.h"
#include "ship/debug/CrashHandler.h"
#include "ship/events/Events.h"
#include "ship/log/Logger.h"
#include "ship/resource/ResourceManager.h"
#include "ship/resource/archive/Archive.h"
#include "ship/resource/archive/ArchiveManager.h"
#include "ship/thread/ThreadPool.h"
#include "ship/window/FileDrop.h"

#include "check_data.h"
#include "debug_window.h"
#include "pad_bind.h"
#include "port/crash_handler.h"
#include "port/report.h"
#include "port/tools.h"
#include "port/mods.h"
#include "port/quit.h"
#include "port/controls_help.h"
#include "ship/controller/physicaldevice/ConnectedPhysicalDeviceManager.h"
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>   // (the ROM's file picker)
#include <objbase.h>
#include <crtdbg.h>
#endif
#if __has_include("amann_build.h")
#include "amann_build.h"   // the build's name for the reports: the commit (cmake/BuildStamp.cmake, made each build)
#endif
#ifndef AMANN_BUILD
#define AMANN_BUILD "unknown"
#endif
#ifndef AMANN_VERSION
#define AMANN_VERSION "?"   // (CMakeLists.txt: project's VERSION)
#endif
#include "gfx_draw.h"
#include "ship/window/gui/Gui.h"
#include "port/rom.h"
#include "port/rom_setup.h"   // (a first start: the ROM found or chosen)
#include "port/data_image.h"
#include "port/boot.h"
#include "port/port_log.h"
#include "port/contpak.h"
#include "port/script.h"
#include "port/gfx_walk.h"
#include "port/screenshot.h"
#include "port/save_picture.h"   // U58
#include "port/audio_out.h"
#include "port/image2d.h"
#include "port/picture.h"
#include "port/inv_sections.h"   // (U98)
#include "port/music_new.h"   // (MUSIC NEW, 2026-12-14)
#include "port/sprint.h"
#include "port/mouse_menu.h"   // (U45, Q48)
#include "port/enhance.h"   // PORT (stage L0)
#include "port/dialog_skip.h"   // PORT (L9)
#include "port/pad.h"
#include "port/volume.h"
#include "port/watchdog.h"   // PORT (P5, J4): the freeze watchdog
#include "port/story.h"   // (M16, from Eternal Chaos)
#include "port/check_all.h"   // (M18, from Eternal Chaos)
#include "port/record_steps.h"   // (M20, from Eternal Chaos)
#include "port/launch.h"   // (the test audit's item 6: the switches' runs, shared with the Linux check)
#include "port/run_frame.h"   // (item 6: a frame's retraces, shared with the Linux check)
#include <SDL3/SDL_events.h>     // (the pads' events nobody reads: the main loop)
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_mouse.h>     // (U46f: the pointer's pictures)
#include <SDL3/SDL_surface.h>
#include <stb_image.h>          // (U46f: libultraship's PNG reader)
#include "port/cursor_art.h"
#include "port/button_icons.h"   // (U50, Q61)
#include "port/old_pads.h"   // (U87, Q84)
#include "libultraship/bridge/audiobridge.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <filesystem>

namespace {

// PORT (U46f, port/cursor_art.h): Jeremy's pointer pictures, as SDL cursors at the game's pixel size (made again when the
// window's height changes the size); the system's arrow when there is no `cursor.png`, and for the F2 panel.
struct PointerArt {
    bool loaded = false;
    std::vector<u8> pixels[2];   // cursor.png, cursor-press.png (RGBA; empty: none)
    int w[2] = {0, 0}, h[2] = {0, 0};
    int factor = 0;
    SDL_Cursor* cursors[2] = {nullptr, nullptr};
    SDL_Cursor* shown = nullptr;
#ifdef _WIN32
    HWND hwnd = nullptr;          // libultraship's DirectX 11 window (none with OpenGL: SDL's window, SDL's cursors)
    bool hwndLooked = false;
    HCURSOR win[2] = {nullptr, nullptr};
    HCURSOR winShown = nullptr;
    bool keptIn = false;          // (B133: PointerKeepIn)
#endif
};
PointerArt sPointer;

#ifdef _WIN32
// (U46f) DirectX 11 runs in libultraship's own Win32 window (class "N64GAME"), which SDL's cursors never reach: there the
// pictures are made Win32 cursors and set as the window class's cursor, so Windows keeps them as the mouse moves.
BOOL CALLBACK PointerFindWindow(HWND hwnd, LPARAM out) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    wchar_t cls[16] = {};
    if (pid == GetCurrentProcessId() && GetClassNameW(hwnd, cls, 16) > 0 && wcscmp(cls, L"N64GAME") == 0) {
        *(HWND*)out = hwnd;
        return FALSE;
    }
    return TRUE;
}

// A Win32 cursor from RGBA pixels (straight alpha), the click at the top-left pixel
HCURSOR PointerWinCursor(const u8* rgba, int w, int h) {
    BITMAPV5HEADER bi = {};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = w;
    bi.bV5Height = -h;   // (rows top-down)
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;
    void* bits = nullptr;
    HDC dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, dc);
    std::vector<u8> maskBits((size_t)((w + 15) / 16) * 2 * h, 0);   // (all 0: the colour picture's alpha decides)
    HBITMAP mask = CreateBitmap(w, h, 1, 1, maskBits.data());
    HCURSOR cursor = nullptr;
    if (color && mask && bits) {
        u8* to = (u8*)bits;
        for (int i = 0; i < w * h; i++) {   // (RGBA to BGRA)
            to[i * 4 + 0] = rgba[i * 4 + 2];
            to[i * 4 + 1] = rgba[i * 4 + 1];
            to[i * 4 + 2] = rgba[i * 4 + 0];
            to[i * 4 + 3] = rgba[i * 4 + 3];
        }
        ICONINFO info = {};
        info.fIcon = FALSE;
        info.xHotspot = 0;
        info.yHotspot = 0;
        info.hbmMask = mask;
        info.hbmColor = color;
        cursor = (HCURSOR)CreateIconIndirect(&info);
    }
    if (color) DeleteObject(color);
    if (mask) DeleteObject(mask);
    return cursor;
}

// Set the window's cursor (nullptr: the system's arrow), at once when the mouse is over the window
void PointerWinSet(HCURSOR cursor) {
    if (!cursor) cursor = LoadCursor(nullptr, IDC_ARROW);
    if (cursor == sPointer.winShown) return;
    SetClassLongPtrW(sPointer.hwnd, GCLP_HCURSOR, (LONG_PTR)cursor);
    POINT p;
    RECT r;
    if (GetCursorPos(&p) && ScreenToClient(sPointer.hwnd, &p) && GetClientRect(sPointer.hwnd, &r) && PtInRect(&r, p))
        SetCursor(cursor);
    sPointer.winShown = cursor;
}

// (U113, Jeremy 2026-12-12: in battle the pointer "doesn't really show until you move it") Showing the cursor again
// leaves Windows drawing nothing until the next mouse message brings the window's class cursor: set it now
void PointerWinRefresh() {
    if (!sPointer.hwnd) return;
    HCURSOR cursor = sPointer.winShown ? sPointer.winShown : LoadCursor(nullptr, IDC_ARROW);
    POINT p;
    RECT r;
    if (GetCursorPos(&p) && ScreenToClient(sPointer.hwnd, &p) && GetClientRect(sPointer.hwnd, &r) && PtInRect(&r, p))
        SetCursor(cursor);
}

// (B133) The game's picture on the desktop; false when the pointer isn't the game's to move or to hold (another window
// is in front, or the game is minimised)
bool PointerWinArea(RECT* area) {
    RECT r;
    if (!sPointer.hwnd || GetForegroundWindow() != sPointer.hwnd || IsIconic(sPointer.hwnd) ||
        !GetClientRect(sPointer.hwnd, &r) || r.right < 64 || r.bottom < 64)
        return false;
    POINT a = {0, 0}, b = {r.right, r.bottom};
    if (!ClientToScreen(sPointer.hwnd, &a) || !ClientToScreen(sPointer.hwnd, &b)) return false;
    area->left = a.x;
    area->top = a.y;
    area->right = b.x;
    area->bottom = b.y;
    return true;
}
#endif

// (B133, Jeremy 2026-12-22: "getting the mouse back feels kind of buggy still") Show or hide the pointer; called again
// every 15 frames. libultraship's SetCursorVisibility(false) takes one off Windows' count of ShowCursor calls each time,
// so a minute hidden in a battle left the count 240 under, and showing it gives back 15 a call: four seconds without a
// pointer, moved or not (what U113 took for Windows waiting for a move). Its own window's count is held at 0 or -1 here.
void PointerVisible(Ship::Window& window, bool visible) {
#ifdef _WIN32
    if (sPointer.hwnd) {
        static bool was = false;   // (shown at the last call)
        int count = Port_CursorCount([](bool on) -> int { return ShowCursor(on ? TRUE : FALSE); }, visible);
        if (visible) PointerWinRefresh();
        // (for a report: shown for 15 frames and Windows itself says it isn't drawing it)
        static int lines = 0;
        CURSORINFO info = {};
        info.cbSize = sizeof info;
        if (visible && was && lines < 20 && GetForegroundWindow() == sPointer.hwnd && GetCursorInfo(&info) &&
            info.flags != CURSOR_SHOWING) {
            lines++;
            Port_Log("mouse: the game shows the pointer, Windows doesn't (state %lu, count %d)", (unsigned long)info.flags, count);
        }
        was = visible;
        return;
    }
#endif
    window.SetCursorVisibility(visible);
}

// (B133, Jeremy: "we might need to add a function to get it to appear in the center or something whenever used") The
// pointer comes back after `away` frames hidden (a battle's menu or aim, a conversation's answers, a box): put it in the
// middle of the picture, or on the entry highlighted in a battle's held menu (Port_MouseHome). After less than a second
// (a menu changing its page) it stays where it was, unless that is outside the window. True if it was moved.
bool PointerComeBack(u32 away) {
#ifdef _WIN32
    RECT area;
    POINT p;
    if (!PointerWinArea(&area) || !GetCursorPos(&p)) return false;
    bool outside = !PtInRect(&area, p);
    if (away < 60 && !outside) return false;
    int w = area.right - area.left, h = area.bottom - area.top, x = w / 2, y = h / 2;
    float gx, gy;
    Port_MouseHome(&gx, &gy);
    Port_MouseGameToWindow(gx, gy, w, h, &x, &y);
    x = x < 0 ? 0 : x > w - 1 ? w - 1 : x;
    y = y < 0 ? 0 : y > h - 1 ? h - 1 : y;
    if (!SetCursorPos(area.left + x, area.top + y)) return false;
    Port_Log("mouse: the pointer back after %u frames, put at (%.0f, %.0f)%s", away, gx, gy,
             outside ? " (it was outside the window)" : "");
    return true;
#else
    (void)away;
    return false;
#endif
}

// (B133, Jeremy: "One time the mouse came out of the window and was hard to get back into it") Hold the pointer inside
// the window, or let it go; each frame. Captured (walking), libultraship holds it itself, in the middle. True if it was
// taken hold of now (the pointer may have been moved in).
bool PointerKeepIn(bool keep, bool captured) {
#ifdef _WIN32
    RECT area, now;
    bool in = keep && PointerWinArea(&area), taken = false;
    if (in) {
        if (!GetClipCursor(&now) || !EqualRect(&now, &area)) taken = ClipCursor(&area) != FALSE;   // (Windows drops it at times)
    } else if (sPointer.keptIn && !captured)
        ClipCursor(nullptr);
    sPointer.keptIn = in;
    return taken;
#else
    (void)keep;
    (void)captured;
    return false;
#endif
}

void PointerLoad(const std::string& exeDir) {
    sPointer.loaded = true;
    const char* names[2] = {"cursor.png", "cursor-press.png"};
    for (int i = 0; i < 2; i++)
        for (const std::string& path : Port_CursorPaths(exeDir, names[i])) {
            int w = 0, h = 0, n = 0;
            stbi_uc* data = stbi_load(path.c_str(), &w, &h, &n, 4);
            if (!data) continue;
            if (w <= 256 && h <= 256) {
                sPointer.pixels[i].assign(data, data + (size_t)w * h * 4);
                sPointer.w[i] = w;
                sPointer.h[i] = h;
                Port_Log("mouse: the pointer's picture %s (%d x %d)", path.c_str(), w, h);
            } else Port_Log("mouse: %s is %d x %d: too big for a pointer (256 at most), not used", path.c_str(), w, h);
            stbi_image_free(data);
            break;
        }
}

// Show the pointer's picture (custom: a menu's pointer; pressed: the left button down) or the system's arrow
void PointerShow(const std::string& exeDir, int windowHeight, bool custom, bool pressed) {
    if (!sPointer.loaded) PointerLoad(exeDir);
#ifdef _WIN32
    if (!sPointer.hwndLooked) {
        sPointer.hwndLooked = true;
        EnumWindows(PointerFindWindow, (LPARAM)&sPointer.hwnd);
        if (sPointer.hwnd) Port_Log("mouse: the pointer's pictures as Windows cursors (the DirectX 11 window)");
    }
#endif
    SDL_Cursor* want = nullptr;
    int pick = -1;   // (the picture shown: 0 the pointer, 1 pressed; -1 the system's arrow)
    if (custom && !sPointer.pixels[0].empty()) {
        int factor = Port_CursorFactor(windowHeight);
        if (factor != sPointer.factor) {   // (the window's size changed: the pictures made again at the new size)
            for (int i = 0; i < 2; i++) {
#ifdef _WIN32
                if (sPointer.win[i]) {
                    if (sPointer.win[i] == sPointer.winShown) PointerWinSet(nullptr);
                    DestroyCursor(sPointer.win[i]);
                    sPointer.win[i] = nullptr;
                }
#endif
                if (sPointer.cursors[i] && sPointer.cursors[i] == sPointer.shown) {
                    SDL_SetCursor(SDL_GetDefaultCursor());
                    sPointer.shown = nullptr;
                }
                if (sPointer.cursors[i]) SDL_DestroyCursor(sPointer.cursors[i]);
                sPointer.cursors[i] = nullptr;
                std::vector<u8> big;
                if (sPointer.pixels[i].empty() ||
                    !Port_CursorScale(sPointer.pixels[i].data(), sPointer.w[i], sPointer.h[i], factor, &big))
                    continue;
                int bw = sPointer.w[i] * factor, bh = sPointer.h[i] * factor;
#ifdef _WIN32
                if (sPointer.hwnd) {
                    sPointer.win[i] = PointerWinCursor(big.data(), bw, bh);
                    if (!sPointer.win[i]) Port_Log("mouse: Windows refused the pointer's picture %d (%d x %d)", i, bw, bh);
                    continue;
                }
#endif
                SDL_Surface* s = SDL_CreateSurfaceFrom(bw, bh, SDL_PIXELFORMAT_RGBA32, big.data(), bw * 4);
                if (s) {
                    sPointer.cursors[i] = SDL_CreateColorCursor(s, 0, 0);   // (the click: the top-left pixel)
                    SDL_DestroySurface(s);
                }
            }
            sPointer.factor = factor;
        }
        pick = pressed && !sPointer.pixels[1].empty() ? 1 : 0;
        want = pick == 1 && sPointer.cursors[1] ? sPointer.cursors[1] : sPointer.cursors[0];
    }
#ifdef _WIN32
    if (sPointer.hwnd) {
        PointerWinSet(pick < 0 ? nullptr : sPointer.win[pick] ? sPointer.win[pick] : sPointer.win[0]);
        return;
    }
#endif
    if (want != sPointer.shown) {
        SDL_SetCursor(want ? want : SDL_GetDefaultCursor());
        sPointer.shown = want;
    }
}

// The window title is the Context's short name.
const std::string kAppName = "Ship Of Amann";
const std::string kConfigFile = "ship-of-amann.cfg.json";

// The picture's shape (stage H; port/picture.h), from the CVar gAmannPicture (0 4:3, the default; 1 wide), applied
// through libultraship's "advanced resolution": a 4:3 aspect renders the game at 4:3 and pillarboxes it in a wider
// window (vanilla, with the N64's overscan borders); the aspect off (0) makes Fast3D draw the viewport across the
// window with the game's own projection, showing the wider field undistorted (measured in H2), every 2D rectangle
// narrowed back to a 4:3 centre; the game leaves the borders out and draws its full-screen 2D wide. The CVar names are libultraship's (CVAR_PREFIX_ADVANCED_RESOLUTION,
// libultraship/cmake/cvars.cmake: defined for its own code only).
// The pad's default layout (stage I; port/pad.h), given to libultraship's ControlDeck in place of its own. Keyboard:
// libultraship's keys plus Shift for Sprint. Xbox pad: left stick walks, the right stick is the camera stick
// (ControlDeck fills the pad's right_stick from it by its own stick defaults), the D-pad is the C buttons, A/B = A/B,
// Start, LT = Z (sneak), RB/LB = R/L, the left stick's click = Sprint. (libultraship's own defaults had the right
// stick on the C buttons and R on RT.) The N64's D-pad has no pad buttons: the stick serves in menus.
std::shared_ptr<Ship::GuiWindow> sDebugPanel;   // (the F2 panel: the mouse isn't captured while it shows)
std::shared_ptr<Ship::ControllerDefaultMappings> MakePadDefaults() {
    using Ship::KbScancode;
    return std::make_shared<LUS::ControllerDefaultMappings>(
    // Layout 3 (2026-10-30, Jeremy: menus "sometimes use the move keys and sometimes the C keys"): the arrows and the
    // pad's D-pad are the N64 D-pad, so they move through every menu as WASD / the left stick do; the C buttons (the
    // menus' extra jobs: C-down held for details, C-left/right another member or group) on I/J/K/L and the right stick
    // (pushed; Y = C-up and X = C-down too); L / R (the pause menu's pages) on Q / E. The mouse (pad.cpp, the loop
    // below): walking free it turns the camera; elsewhere the left button is A and the right C-down.
    // Layout 4 (P1, 2026-11-02): the right stick is no longer mapped to the C buttons here: pad.cpp makes the C
    // presses from it (menus always; in battle while the stick is pressed in, the R-stick button below).
        std::unordered_map<CONTROLLERBUTTONS_T, std::unordered_set<KbScancode>>{
            { BTN_A, { KbScancode::LUS_KB_X } },           { BTN_B, { KbScancode::LUS_KB_C } },
            { BTN_L, { KbScancode::LUS_KB_Q } },           { BTN_R, { KbScancode::LUS_KB_E } },
            { BTN_Z, { KbScancode::LUS_KB_Z } },           { BTN_START, { KbScancode::LUS_KB_SPACE } },
            { BTN_CUP, { KbScancode::LUS_KB_I } },         { BTN_CDOWN, { KbScancode::LUS_KB_K } },
            { BTN_CLEFT, { KbScancode::LUS_KB_J } },       { BTN_CRIGHT, { KbScancode::LUS_KB_L } },
            { BTN_DUP, { KbScancode::LUS_KB_ARROWKEY_UP } },     { BTN_DDOWN, { KbScancode::LUS_KB_ARROWKEY_DOWN } },
            { BTN_DLEFT, { KbScancode::LUS_KB_ARROWKEY_LEFT } }, { BTN_DRIGHT, { KbScancode::LUS_KB_ARROWKEY_RIGHT } },
            { PORT_BTN_SPRINT, { KbScancode::LUS_KB_SHIFT, KbScancode::LUS_KB_RSHIFT } } },
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, KbScancode>>>{},   // (WASD: the default)
        std::unordered_map<CONTROLLERBUTTONS_T, std::unordered_set<SDL_GamepadButton>>{
            { BTN_A, { SDL_GAMEPAD_BUTTON_SOUTH } },           { BTN_B, { SDL_GAMEPAD_BUTTON_EAST } },
            { BTN_L, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER } },   { BTN_R, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER } },
            { BTN_START, { SDL_GAMEPAD_BUTTON_START } },
            { BTN_CUP, { SDL_GAMEPAD_BUTTON_NORTH } },         { BTN_CDOWN, { SDL_GAMEPAD_BUTTON_WEST } },
            { BTN_DUP, { SDL_GAMEPAD_BUTTON_DPAD_UP } },       { BTN_DDOWN, { SDL_GAMEPAD_BUTTON_DPAD_DOWN } },
            { BTN_DLEFT, { SDL_GAMEPAD_BUTTON_DPAD_LEFT } },   { BTN_DRIGHT, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT } },
            { PORT_BTN_SPRINT, { SDL_GAMEPAD_BUTTON_LEFT_STICK } },
            { PORT_BTN_RSTICK, { SDL_GAMEPAD_BUTTON_RIGHT_STICK } } },
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, SDL_GamepadButton>>>{},
        std::unordered_map<CONTROLLERBUTTONS_T, std::vector<std::pair<SDL_GamepadAxis, int32_t>>>{
            { BTN_Z, { { SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1 } } } },   // (P1: the right stick's C buttons are pad.cpp's)
        std::unordered_map<Ship::StickIndex, std::vector<std::pair<Ship::Direction, std::pair<SDL_GamepadAxis, int32_t>>>>{});   // (both sticks: the default)
}
std::unordered_map<CONTROLLERBUTTONS_T, std::string> PadButtonNames() {
    return { { BTN_A, "A" },         { BTN_B, "B" },         { BTN_L, "L" },         { BTN_R, "R" },
             { BTN_Z, "Z" },         { BTN_START, "Start" }, { BTN_CLEFT, "CLeft" }, { BTN_CRIGHT, "CRight" },
             { BTN_CUP, "CUp" },     { BTN_CDOWN, "CDown" }, { BTN_DLEFT, "DLeft" }, { BTN_DRIGHT, "DRight" },
             { BTN_DUP, "DUp" },     { BTN_DDOWN, "DDown" }, { PORT_BTN_SPRINT, "Sprint" },
             { PORT_BTN_RSTICK, "RStick" } };
}
// Port 1's saved mapping predates this layout (a config from before stage I, with libultraship's defaults: the
// right stick on the C buttons): replaced by the layout above once, remembered by the CVar.
void MigratePadLayout(Ship::ControlDeck& deck, Ship::ConsoleVariable& cvars) {
    const int kLayout = 5;   // 2: one button per action (I4e); 3: arrows / D-pad navigate, C on I/J/K/L and the right stick,
                             // L/R on Q/E (2026-10-30); 4: the right stick's C buttons made by pad.cpp, R3 a button
                             // (P1, 2026-11-02); 5: no button on a stick's direction (U30, B88: one bound by hand on the
                             // Controls page); a config from before 3 is reset once, a layout 3 or 4 one only changed
    int had = cvars.GetInteger("gAmannPadLayout", 0);
    if (had >= kLayout) return;
    auto controller = deck.GetControllerByPort(0);
    if (controller && had == 3) {
        // (P1) only what layout 4 changed, so the player's own rebinds stay: each C button's mappings from the right
        // stick's axes go (libultraship's id "P<port>-B<bit>-SDLA<axis>-AD<P|N>"; SDL's right stick is axes 2 and 3),
        // and the R-stick button gets its default (the stick's click)
        int dropped = 0;
        for (CONTROLLERBUTTONS_T bit : { BTN_CUP, BTN_CDOWN, BTN_CLEFT, BTN_CRIGHT }) {
            auto button = controller->GetButton(bit);
            if (!button) continue;
            std::vector<std::string> ids;
            for (auto& [id, mapping] : button->GetAllButtonMappings())
                if (id.find("-SDLA" + std::to_string((int)SDL_GAMEPAD_AXIS_RIGHTX) + "-") != std::string::npos ||
                    id.find("-SDLA" + std::to_string((int)SDL_GAMEPAD_AXIS_RIGHTY) + "-") != std::string::npos)
                    ids.push_back(id);
            for (auto& id : ids) button->ClearButtonMapping(id);
            dropped += (int)ids.size();
        }
        auto rstick = controller->GetButton(PORT_BTN_RSTICK);
        if (rstick && rstick->GetAllButtonMappings().empty()) rstick->AddDefaultMappings(Ship::PhysicalDeviceType::SDLGamepad);
        Port_Log("pad: port 1's layout 3 changed to layout 4: %d right-stick C mappings dropped, R3 added", dropped);
    }
    if (controller && (had == 3 || had == 4)) {
        // (U30, B88) layout 5: every button's mappings on a stick's direction go (the Controls page bound any press);
        // a button left with no pad mapping gets its default back; the player's other rebinds stay
        int dropped = 0;
        for (auto& [bit, button] : controller->GetAllButtons()) {
            std::vector<std::string> ids;
            bool padLeft = false;
            for (auto& [id, mapping] : button->GetAllButtonMappings()) {
                bool stick = false;
                for (int axis = SDL_GAMEPAD_AXIS_LEFTX; axis <= SDL_GAMEPAD_AXIS_RIGHTY; axis++)
                    stick |= id.find("-SDLA" + std::to_string(axis) + "-") != std::string::npos;
                if (stick) ids.push_back(id);
                else if (mapping->GetPhysicalDeviceType() == Ship::PhysicalDeviceType::SDLGamepad) padLeft = true;
            }
            if (ids.empty()) continue;
            for (auto& id : ids) button->ClearButtonMapping(id);
            if (!padLeft) button->AddDefaultMappings(Ship::PhysicalDeviceType::SDLGamepad);
            button->SaveButtonMappingIdsToConfig();
            dropped += (int)ids.size();
            Port_Log("pad: button 0x%04X: %d stick mapping(s) dropped%s", (unsigned)bit, (int)ids.size(),
                     padLeft ? "" : ", its default pad button back");
        }
        Port_Log("pad: port 1's layout changed to layout 5: %d button mappings on a stick dropped", dropped);
    } else if (controller && had < 3) {
        controller->ClearAllMappings();
        controller->AddDefaultMappings(Ship::PhysicalDeviceType::Keyboard);
        controller->AddDefaultMappings(Ship::PhysicalDeviceType::Mouse);
        controller->AddDefaultMappings(Ship::PhysicalDeviceType::SDLGamepad);
        Port_Log("pad: port 1's layout set to the game's defaults (layout %d)", kLayout);
    }
    cvars.SetInteger("gAmannPadLayout", kLayout);
    cvars.Save();
}
void ApplyPicture(Ship::ConsoleVariable& cvars, Port_PictureShape shape) {
    bool wide = shape == PORT_PICTURE_WIDE;
    cvars.SetInteger("gAdvancedResolution.Enabled", 1);
    cvars.SetFloat("gAdvancedResolution.AspectRatioX", wide ? 0.0f : 4.0f);
    cvars.SetFloat("gAdvancedResolution.AspectRatioY", wide ? 0.0f : 3.0f);
    if (cvars.Get("gAdvancedResolution.VerticalResolutionToggle") == nullptr)
        cvars.SetInteger("gAdvancedResolution.VerticalResolutionToggle", 0);
}
void SetPictureDefaults(Ship::ConsoleVariable& cvars) {
    // Q46: always wide (an old config's gAmannPicture 0 is ignored)
    Port_PictureSetSetting(PORT_PICTURE_WIDE);
    ApplyPicture(cvars, PORT_PICTURE_WIDE);
}
// Q46: the game is meant to be played full screen. A config that has never had this default (a new one, or one from
// an older build) starts full screen once; after that the player's choice (Alt+Enter) is remembered by libultraship.
// libultraship's own full-screen key is F11, which is also the port's bug report: it is moved off (-1: no key) when
// the config doesn't name one, and Alt+Enter toggles instead (port/debug_window.cpp).
void SetWindowDefaults(Ship::Config& config) {
    if (!config.Contains("Amann.FullscreenDefault")) {
        config.SetBool("Window.Fullscreen.Enabled", true);
        config.SetBool("Amann.FullscreenDefault", true);
        config.Save();
        Port_Log("window: full screen by default (Q46)");
    }
    if (!config.Contains("Shortcuts.Fullscreen")) config.SetInt("Shortcuts.Fullscreen", -1);
    // the window Alt+Enter makes when there has been none: two thirds of the screen, in its middle (libultraship's: 640x480);
    // the same when the size kept is no window's: closed while minimised, it was kept as 0 x 0 and the next start's was a speck
    if (config.GetInt("Window.Width", 0) < 320 || config.GetInt("Window.Height", 0) < 240) {
        int w = 1920, h = 1080;
#ifdef _WIN32
        w = GetSystemMetrics(SM_CXSCREEN);
        h = GetSystemMetrics(SM_CYSCREEN);
#endif
        config.SetInt("Window.Width", w * 2 / 3);
        config.SetInt("Window.Height", h * 2 / 3);
        config.SetInt("Window.PositionX", w / 6);
        config.SetInt("Window.PositionY", h / 6);
    }
}

void CrashMessage(const std::string& folder);
bool sScriptRun = false;   // a --script run (check everything's runs too): no box after a crash, nobody may close it
bool sCrashTold = false;   // the box was shown (CrashMessage): the abort() that ends the program says nothing more
bool sLusHandler = false;  // libultraship's crash handler is there
std::string sStopped;      // what the game's own CRASH said (OnGameCrash), for the report OnLusCrash writes

// An exception nothing caught ends the program with "abort() has been called" and nothing in the logs: libultraship's
// DirectX code throws on a failed call or a shader that doesn't compile. Log it first, with what was going on.
void OnTerminate() {
    std::string what = "no exception (std::terminate was called)";
    if (std::exception_ptr e = std::current_exception()) {
        try {
            std::rethrow_exception(e);
        } catch (const std::exception& x) {
            what = x.what();
        } catch (...) {
            what = "an exception that isn't a std::exception";
        }
    }
    OSSched* sched = Port_GameBooted() ? Port_GameScheduler() : nullptr;
    Port_Log("CRASH: an uncaught exception at retrace %u, while %s: %s", sched ? sched->retraceCount : 0,
             Port_Phase(), what.c_str());
    std::cerr << "Ship Of Amann: crashed (logs/ship-of-amann-port.txt): " << what << std::endl;
    // the report (stage J, port/report.h) and a word about where it is
    std::string folder = Port_ReportWrite("crash", ("an uncaught exception: " + what).c_str(), nullptr);
    CrashMessage(folder);
    std::abort();
}

// The game's own CRASH: a state it can't go on from (a block freed twice, no memory left, a file it can't use). It ended in
// abort(), which only a Debug build says anything about: the release closed without a word. A breakpoint instead goes the
// way of every other crash: libultraship's handler takes the stack, OnLusCrash writes the report and shows the box.
void OnGameCrash(const char* pos, const char* cause) {
    sStopped = std::string("the game's CRASH at ") + (pos ? pos : "?") + ": " + (cause ? cause : "?");
    Port_Log("the game stopped: %s: %s", pos ? pos : "?", cause ? cause : "?");
#ifdef _WIN32
    if (sLusHandler) __debugbreak();
#endif
    CrashMessage(Port_ReportWrite("crash", sStopped.c_str(), nullptr));   // (while libultraship starts or ends: no stack)
    std::abort();
}
// abort() from anywhere else (libultraship's, when it can't read its shaders): the same.
void OnAbort(int) {
    if (!sCrashTold && sStopped.empty()) OnGameCrash("abort()", "called by one of the program's libraries (libultraship's log may say why)");
}

// What Windows is asked for while the game is in front (`in`, each frame; not in front, before a box and at the end all of
// it is given back):
//   - the screen stays on (`screen`): a controller isn't "activity" to Windows, so the screen dimmed, went off or locked
//     in the middle of playing with one;
//   - Shift pressed five times (it sprints) doesn't put Windows' Sticky Keys box over the game: its shortcut is off
//     meanwhile, as Microsoft has games do. Someone who uses Sticky Keys keeps them as they are.
void AskWindows(bool in, bool screen) {
#ifdef _WIN32
    static bool screenOn = false, was = false, shortcutOff = false;
    static STICKYKEYS keys = {};
    if (screenOn != (in && screen)) {
        screenOn = !screenOn;
        SetThreadExecutionState(screenOn ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
    }
    if (in == was) return;
    was = in;
    if (in) {
        keys.cbSize = sizeof keys;
        shortcutOff = SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof keys, &keys, 0) &&
                      (keys.dwFlags & (SKF_STICKYKEYSON | SKF_HOTKEYACTIVE)) == SKF_HOTKEYACTIVE;
        if (!shortcutOff) return;
        STICKYKEYS off = keys;
        off.dwFlags &= ~(DWORD)(SKF_HOTKEYACTIVE | SKF_CONFIRMHOTKEY);
        SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof off, &off, 0);   // (until the PC restarts at most: not saved)
    } else if (shortcutOff) {
        SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof keys, &keys, 0);
        shortcutOff = false;
    }
#else
    (void)in;
    (void)screen;
#endif
}

#ifdef _WIN32
// (Jeremy, 2026-12-14: "the mouse doesn't show over the crash popup") The game hides Windows' pointer (it draws its
// own, or none) and may hold it in the window: before a box the player must click, the system's arrow, free
static void PointerForBox() {
    ClipCursor(nullptr);
    ReleaseCapture();
    for (int i = 0; i < 64 && ShowCursor(TRUE) < 0; i++) {}   // (Windows counts hides: show until it shows)
    SetCursor(LoadCursor(nullptr, IDC_ARROW));
}
#endif

// Says where the report went and who to send it to (Windows: a box in front of the game, then the folder opened;
// the console otherwise). The freeze watchdog is stopped first: a box waiting for OK is not a freeze (it wrote a
// second, misleading report while the box sat behind the full-screen window).
void CrashMessage(const std::string& folder) {
    sCrashTold = true;
    Port_WatchdogStop();
    AskWindows(false, false);
    std::string text = folder.empty()
        ? std::string("Ship Of Amann crashed, and the report couldn't be saved.\n\nPlease send the logs folder (next to "
                      "the game) to:\n")
        : "Ship Of Amann crashed. Sorry!\n\nA report was saved in:\n" + folder +
              "\n\nPlease zip that folder and send it to:\n";
    text += "    Email: " PORT_REPORT_EMAIL "\n    Discord: " PORT_REPORT_DISCORD "\n\n";
    text += folder.empty() ? "Thank you!" : "The folder opens when you press OK. Thank you!";
#ifdef _WIN32
    if (sScriptRun) {   // (the report, the log and the exit code say it; a box would hold the run until its timeout)
        std::cerr << text << std::endl;
        return;
    }
    if (HWND game = GetActiveWindow()) ShowWindow(game, SW_MINIMIZE);   // (a full-screen window hid the box)
    PointerForBox();
    MessageBoxA(nullptr, text.c_str(), "Ship Of Amann crashed", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND);
    if (!folder.empty()) ShellExecuteA(nullptr, "open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    std::cerr << text << std::endl;
#endif
}

// libultraship's crash handler (an access violation): its buffer holds the stack it printed; our report takes it
// and the handler's log gets our state too.
void OnLusCrash(char* buffer, size_t* size) {
    std::string folder = Port_ReportWrite("crash", sStopped.empty() ? "an access violation (libultraship's handler: the stack below)"
                                                                    : (sStopped + " (the stack below)").c_str(), buffer);
    std::string note = "\n[amann] the report: " + (folder.empty() ? std::string("(none)") : folder) + "\n";
    size_t have = strlen(buffer);
    if (have + note.size() + 1 < *size) {
        strcpy(buffer + have, note.c_str());
    }
    CrashMessage(folder);
}

#ifdef _WIN32
// A Debug-CRT assertion (ImGui's, the CRT's): logged and reported, then the debugger break (an access-violation-like
// exception libultraship's handler catches: the stack lands in its log and in a second report).
int OnCrtReport(int type, char* message, int* retVal) {
    if (type != _CRT_ASSERT && type != _CRT_ERROR) return FALSE;
    Port_Log("CRASH: a CRT %s: %s", type == _CRT_ASSERT ? "assertion" : "error", message ? message : "?");
    std::string folder = Port_ReportWrite("crash", (std::string("a CRT assertion: ") + (message ? message : "?")).c_str(), nullptr);
    CrashMessage(folder);
    *retVal = 1;   // break
    return TRUE;   // (no dialog)
}
#endif

std::weak_ptr<Ship::ResourceManager> gResources;   // for the mods (E4)

// A mod file's bytes from libultraship's archives (port/mods.h).
bool ModFileFromArchives(const char* path, std::vector<u8>* bytes, std::string* archive) {
    auto resources = gResources.lock();
    auto archives = resources ? resources->GetArchiveManager() : nullptr;
    if (!archives || !archives->HasFile(path)) return false;
    auto file = archives->LoadFile(path);
    if (!file || !file->IsLoaded || !file->Buffer) return false;
    bytes->assign(file->Buffer->begin(), file->Buffer->end());
    if (archive) {
        auto from = archives->GetArchiveFromFile(path);
        *archive = from ? from->GetPath() : "?";
    }
    return true;
}

// The mods found (M4): each archive in the mods folder with its game files (borg/<n>.b<t>), which archive's copy of
// each file the game gets (the one loaded last: libultraship's AddFileToVfs), and its own amann/mod.json (the
// N64 Editor's: the ROM it was made against; read from that archive, since every mod has one at that path). Kept for
// the F2 panel and the reports (port/mods.h), and summed up in the port's log.
// M5: `order` is the mods' files as handed to libultraship (Port_ModLoadOrder), so the list is in load order and
// only those (M4 picked archives by "mods" in their path: an empty mods folder, opened as a folder archive, or any
// archive under a folder named so, was listed). `missing`: names load-order.txt gives with no file.
// T0c: the mounted archive for a mod file: the same path, else (case and slashes aside) the same full path, else the
// same file name (the T0c test mods weren't matched on Windows though libultraship added them: logged to find why)
static std::shared_ptr<Ship::Archive> FindModArchive(Ship::ArchiveManager& archives, const std::string& path) {
    auto fold = [](std::string s) {
        for (char& c : s) c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
        return s;
    };
    auto all = archives.GetArchives();
    for (const auto& open : *all)
        if (std::filesystem::path(open->GetPath()) == std::filesystem::path(path)) return open;
    for (const auto& open : *all)
        if (fold(open->GetPath()) == fold(path)) return open;
    for (const auto& open : *all)
        if (fold(std::filesystem::path(open->GetPath()).filename().string()) == fold(std::filesystem::path(path).filename().string())) {
            Port_Log("mods: %s matched by its file name only (libultraship has \"%s\")", path.c_str(), open->GetPath().c_str());
            return open;
        }
    Port_Log("mods: %s not among libultraship's %zu archives:", path.c_str(), all->size());
    for (const auto& open : *all) Port_Log("mods:   \"%s\"", open->GetPath().c_str());
    return nullptr;
}

void LogMods(Ship::ResourceManager& resources, const std::string& folder, const std::vector<std::string>& order,
             const std::vector<std::string>& missing) {
    auto archives = resources.GetArchiveManager();
    if (!archives) return;
    std::vector<Port_Mod> mods;
    for (const std::string& path : order) {
        std::shared_ptr<Ship::Archive> a = FindModArchive(*archives, path);
        Port_Mod m;
        m.path = path;
        m.file = std::filesystem::path(path).filename().string();
        if (!a) {   // (libultraship couldn't open it: logged by libultraship too)
            m.opened = false;
            m.name = m.file;
            mods.push_back(std::move(m));
            continue;
        }
        const auto& manifest = a->GetManifest();
        m.name = manifest.Name;
        m.version = manifest.Version;
        m.author = manifest.Author;
        m.description = manifest.Description;
        if (auto list = a->ListFiles())
            for (const auto& [hash, file] : *list) {
                Port_ModFile f;
                if (!Port_ModBorgPath(file, &f.borg, &f.type)) continue;
                auto from = archives->GetArchiveFromFile(file);
                f.used = from && from->GetPath() == a->GetPath();
                m.files.push_back(f);
            }
        std::sort(m.files.begin(), m.files.end(), [](const Port_ModFile& x, const Port_ModFile& y) {
            return x.type != y.type ? x.type < y.type : x.borg < y.borg;
        });
        if (auto meta = a->LoadFile("amann/mod.json"); meta && meta->IsLoaded && meta->Buffer) {
            auto j = nlohmann::json::parse(meta->Buffer->begin(), meta->Buffer->end(), nullptr, false);
            if (j.is_object()) {
                m.romSha1 = j.value("rom_sha1", "");
                m.madeWith = j.value("made_with", "");
                m.game = j.value("made_for", "");   // (T0c; "game" is the ROM's title, written by the editor since E4)
            }
        }
        mods.push_back(std::move(m));
    }
    // T0c: a mod made for the other game (Ship Of Amann's when it doesn't say) is taken back out before the game reads
    // a file (libultraship rebuilds its file table), so nothing from it reaches the game; then each kept mod's files
    // are marked again by which archive now serves them
    bool removed = false;
    for (Port_Mod& m : mods)
        if (m.opened && !Port_ModForThisGame(m)) {
            auto open = FindModArchive(*archives, m.path);
            std::string mounted = open ? open->GetPath() : "";   // (libultraship's own spelling: RemoveArchive compares strings)
            if (!mounted.empty()) removed = archives->RemoveArchive(mounted) > 0 || removed;
            Port_Log("mods: %s is made for %s: not loaded", m.file.c_str(), Port_ModGameName(m).c_str());
            for (Port_ModFile& f : m.files) f.used = false;
        }
    if (removed)
        for (Port_Mod& m : mods) {
            if (!m.opened || !Port_ModForThisGame(m)) continue;
            // (matched as above: plain path equality is what failed on Windows; Eternal Chaos still compares paths here)
            auto mine = FindModArchive(*archives, m.path);
            for (Port_ModFile& f : m.files) {
                char file[32];
                snprintf(file, sizeof file, "borg/%d.b%d", (int)f.borg, (int)f.type);
                auto from = archives->GetArchiveFromFile(file);
                f.used = from && mine && from->GetPath() == mine->GetPath();
            }
        }
    Port_SetMods(std::move(mods), folder);
    for (const std::string& line : Port_ModSummary()) Port_Log("%s", line.c_str());
    for (const std::string& name : missing)
        Port_Log("mods: %s names %s: no such .o2r in the folder (skipped)", kPortModOrderFile, name.c_str());
}

// libultraship writes the settings over the old ones: the power going or the disk full in the middle left a file it can't
// read, and every setting and key was the default again. The settings a start could read are kept beside them (.bak), and
// used when the file is there but unreadable. (No file at all is a player's reset: the defaults, as before.)
void KeepSettings(const std::string& path) {
    namespace fs = std::filesystem;
    auto readable = [](const std::string& p) {
        std::ifstream in(p);
        return in && nlohmann::json::accept(in);
    };
    std::error_code ec;
    const std::string kept = path + ".bak";
    if (!fs::exists(path, ec)) return;
    if (readable(path)) {
        fs::copy_file(path, kept, fs::copy_options::overwrite_existing, ec);
    } else if (readable(kept)) {
        fs::copy_file(kept, path, fs::copy_options::overwrite_existing, ec);
        Port_Log("settings: %s couldn't be read; the last start's are used", path.c_str());
    }
}

std::shared_ptr<Ship::Context> StartLibultraship(const std::string& exeDir, bool withMods) {
    auto context = Ship::Context::CreateInstance(kAppName, kAppName);
    // Neither CreateInstance nor CreateDefaultInstance marks the Context initialized, but the GUI
    // requires it when the window starts. Context has nothing else to initialize.
    context->Init();
    auto& children = context->GetChildren();

    auto logger = std::make_shared<Ship::Logger>(
        kAppName, Ship::Context::GetPathRelativeToAppDirectory("logs/" + kAppName + ".log"));
    children.Add(logger);
    logger->Init();

    KeepSettings(Ship::Context::GetPathRelativeToAppDirectory(kConfigFile));
    auto config = std::make_shared<Ship::Config>(Ship::Context::GetPathRelativeToAppDirectory(kConfigFile));
    children.Add(config);
    auto cvars = std::make_shared<Ship::ConsoleVariable>(config);
    children.Add(cvars);
    SetPictureDefaults(*cvars);
    SetWindowDefaults(*config);
    // When the sound can't be started, libultraship plays into nothing and saves that as the player's choice: silent from
    // then on. It is no choice here (no menu has it): the sound is tried again at each start.
    if (config->GetString("Window.AudioBackend") == "null") config->Erase("Window.AudioBackend");
    // libultraship's own F2 toggles its mouse capture (the cursor locked to the window: the game doesn't use the
    // mouse), which our F2 panel key fought: closing the panel with its X and pressing F2 captured the mouse. The
    // capture shortcut is moved off F2 (Scroll Lock) when the config doesn't say otherwise.
    if (!config->Contains("Shortcuts.MouseCapture")) config->SetInt("Shortcuts.MouseCapture", Ship::KbScancode::LUS_KB_SCROLL);

    // Same thread count as CreateDefaultInstance (one thread kept back for the game).
    size_t threadCount = std::max(1, (int32_t)std::thread::hardware_concurrency() - 2);
    auto threadPool = std::make_shared<Ship::ThreadPool>(threadCount);
    children.Add(threadPool);
    auto resourceManager = std::make_shared<Ship::ResourceManager>(threadPool);
    children.Add(resourceManager);

    // The window finds the control deck through the Context when it needs it.
    auto window = std::make_shared<Fast::Fast3dWindow>(config, cvars);
    auto controlDeck = std::make_shared<LUS::ControlDeck>(std::vector<CONTROLLERBUTTONS_T>{ PORT_BTN_SPRINT, PORT_BTN_RSTICK },
                                                          MakePadDefaults(), PadButtonNames(), window, cvars);
    children.Add(controlDeck);
    Port_PadBindSetDeck(controlDeck, config, cvars);   // the Controls page's rebinding (stage I4, port/pad_bind.h)
    auto crashHandler = std::make_shared<Ship::CrashHandler>();
    crashHandler->RegisterCallback(OnLusCrash);   // (stage J: the report)
    children.Add(crashHandler);
    auto console = std::make_shared<Ship::Console>();
    children.Add(console);
    children.Add(window);
    auto audio = std::make_shared<Ship::Audio>(Ship::AudioSettings{}, config);
    children.Add(audio);
    children.Add(std::make_shared<Ship::Events>());
    auto fileDrop = std::make_shared<Ship::FileDrop>(window);
    children.Add(fileDrop);
    // The bridge tells libultraship's libultra-style functions (osContInit and the other os* calls, and the C
    // bridges for CVars, the window and audio) where these components are. Programs add it themselves:
    // CreateDefaultInstance fills its caches only if one is there. Without it osContInit finds no ControlDeck.
    auto bridge = std::make_shared<LUS::UltraBridge>();
    children.Add(bridge);

    // f3d.o2r, Fast3D's shaders (made by the build next to the exe, CMakeLists.txt); the game's own assets come from the
    // ROM, not from archives. (The file, not its folder: libultraship then opened every .zip there, a player's zipped ROM
    // or the game's own download. Not libultraship's app directory: that is the folder the program is started from.)
    std::vector<std::string> archives{ (std::filesystem::path(exeDir) / "f3d.o2r").string() };
    std::string modsFolder;
    std::vector<std::string> modOrder, modMissing;
    if (withMods) {
        std::error_code ec;
        auto mods = std::filesystem::path(exeDir) / "mods";
        std::filesystem::create_directories(mods, ec);   // (so players see where mods go)
        modsFolder = mods.string();
        // M5: each mod file in the load order (later wins), not the folder (libultraship's folder listing has no set
        // order, and an empty folder becomes a folder archive)
        modOrder = Port_ModLoadOrder(modsFolder, &modMissing);
        for (const std::string& path : modOrder) archives.push_back(path);
    }
    nlohmann::json resourceArgs;
    resourceArgs["archivePaths"] = archives;
    resourceManager->Init(resourceArgs);
    if (withMods) {
        gResources = resourceManager;
        Port_SetModFileSource(ModFileFromArchives);
        LogMods(*resourceManager, modsFolder, modOrder, modMissing);
    }

    console->Init();
    window->Init();
    sDebugPanel = Port_MakeDebugWindow(cvars, window);
    window->GetGui()->AddGuiWindow(sDebugPanel);   // F2 (port/debug_window.h)
    fileDrop->Init();
    audio->Init();
    bridge->UpdateCaches(context);   // as CreateDefaultInstance does last (the Context clears them when it closes)
    return context;
}

// The game's sound goes to libultraship's audio player (WASAPI on Windows), through the bridge (A6 S3).
int32_t SinkBuffered() {
    return AudioPlayerBuffered();
}
void SinkPlay(const uint8_t* buf, size_t len) {
    AudioPlayerPlayFrame(buf, len);
}

#ifdef _WIN32
// The exe is a windowed program, with no console (CMakeLists.txt). Started from a terminal, its output goes to that
// terminal: a script's result, --check-data, the start-up errors. Output already sent to a file or a pipe (CLion's
// run window, `> out.txt`) stays there. (cmd.exe doesn't wait for a windowed program: `start /wait` does.)
void AttachToTerminal() {
    auto sent = [](DWORD which) {
        HANDLE h = GetStdHandle(which);
        if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;
        DWORD type = GetFileType(h);
        return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
    };
    bool out = sent(STD_OUTPUT_HANDLE), err = sent(STD_ERROR_HANDLE);
    if (out && err) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;   // started from Explorer: nowhere to write
    FILE* f = nullptr;
    if (!out) freopen_s(&f, "CONOUT$", "w", stdout);
    if (!err) freopen_s(&f, "CONOUT$", "w", stderr);
    std::cout.clear();
    std::cerr.clear();
}
#endif

// A failure before the game can start that the player must see (the ROM missing or not the right one): the log, the
// terminal and, on Windows, a box, since there is no console. No box in a script or a --play-here run (nobody may be
// there to close it; the script's terminal and log have the line).
void StartupError(const std::string& text, bool box) {
    Port_Log("%s", text.c_str());
    std::cerr << "Ship Of Amann: " << text << std::endl;
#ifdef _WIN32
    if (box) {
        PointerForBox();
        MessageBoxA(nullptr, text.c_str(), "Ship Of Amann", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    }
#else
    (void)box;
#endif
}

#ifdef _WIN32
// A first start's box and file picker (port/rom_setup.h). The box is SDL's, for its own words on the buttons (it works
// before SDL starts); the picker is Windows' own.
bool RomBox(const std::string& text) {
    static const SDL_MessageBoxButtonData kButtons[] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Choose the ROM"},
                                                        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"}};
    const std::string words = Port_BoxText(text);
    SDL_MessageBoxData box = {};
    box.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    box.title = "Ship Of Amann";
    box.message = words.c_str();
    box.numbuttons = 2;
    box.buttons = kButtons;
    int pressed = 0;
    if (SDL_ShowMessageBox(&box, &pressed)) return pressed == 1;
    Port_Log("rom: SDL's box failed (%s): Windows' own", SDL_GetError());
    return MessageBoxA(nullptr, (words + "\n\nPress OK to choose the ROM.").c_str(), "Ship Of Amann",
                       MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND) == IDOK;
}
std::filesystem::path RomPick() {
    std::wstring file(32768, L'\0');
    OPENFILENAMEW ask = {};
    ask.lStructSize = sizeof ask;
    ask.lpstrTitle = L"Choose your ROM of Aidyn Chronicles: The First Mage";
    ask.lpstrFilter = L"N64 ROMs\0*.z64;*.n64;*.v64;*.zip;*.7z;*.rar\0All files\0*.*\0";   // (a .7z or .rar is told to be unpacked)
    ask.lpstrFile = file.data();
    ask.nMaxFile = (DWORD)file.size();
    ask.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    std::error_code ec;
    const std::filesystem::path folder = std::filesystem::current_path(ec);
    const bool ok = GetOpenFileNameW(&ask) != 0;
    const DWORD error = ok ? 0 : CommDlgExtendedError();   // (0: closed)
    std::filesystem::current_path(folder, ec);   // (the picker can leave it in the ROM's folder: the settings' place)
    if (error) Port_Log("rom: the file picker failed (0x%lX)", (unsigned long)error);
    return ok ? std::filesystem::path(file.c_str()) : std::filesystem::path();
}
#endif

// The folder the exe is in (logs and the ROM are looked for there).
std::string ExeDir(const char* argv0) {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::filesystem::path(buf).parent_path().string();
#else
    std::error_code ec;
    auto p = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path().string();
#endif
    return std::filesystem::absolute(argv0).parent_path().string();
}

// (M18) --check-everything: this exe started again for one run of the list (port/check_all.h), from the working
// folder as it is then, and waited for. The exit code; -1 not started; -2 stopped after the timeout.
int RunSelf(const std::string& exe, const std::vector<std::string>& args, int timeoutSeconds) {
    std::vector<const char*> argv = {exe.c_str()};
    for (const std::string& a : args) argv.push_back(a.c_str());
    argv.push_back(nullptr);
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*)argv.data());
    // (not SDL's "background": that gives no exit code. The exe is a windowed program: no console opens.)
    SDL_Process* p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p) return -1;
    int code = 0;
    Uint64 end = SDL_GetTicks() + (Uint64)timeoutSeconds * 1000;
    while (!SDL_WaitProcess(p, false, &code)) {
        if (SDL_GetTicks() > end) {
            SDL_KillProcess(p, true);
            SDL_WaitProcess(p, true, &code);
            code = -2;
            break;
        }
        SDL_Delay(100);
    }
    SDL_DestroyProcess(p);
    return code;
}
std::string ExePath(const char* argv0) {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return std::filesystem::path(buf).string();
#else
    std::error_code ec;
    auto p = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.string();
#endif
    return std::filesystem::absolute(argv0).string();
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    AttachToTerminal();
    // COM for this thread: the sound (libultraship's WASAPI player), the ROM's file picker and opening the reports folder
    // need it. Nothing asked for it: the sound started only if another part of Windows had COM going by then.
    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
#endif
    std::set_terminate(OnTerminate);
    // Command line: --rom <path> (the ROM to use), --check-data (check the game's data, no window),
    // --script <file> (a scripted run: port/script.h; the exit code says whether it passed), --skip-splash (straight
    // to the title; also the CVar gAmannSkipSplash and the F2 panel), --play-here <region> <cellX> <cellY> [<x> <z> [<y>]]
    // (E5, the editor's "Play here": a new game started fast, then a warp there; mods on; a throwaway Controller Pak),
    // --load-save <name | path.sav> (M23, from Eternal Chaos: a new game, then that save from the save library or a
    // report's save.sav loaded; the player takes over).
    // From Eternal Chaos's test tools (2026-11-23): --story-run [from <step>] [to <step>] [slow] (M16, M17: the story
    // path tools/port/story/main.txt played step by step, fast unless slow; its report logs/story-run.txt; then out),
    // --story-point <step> [profile <name>] (M16: a new game at that story point; the player takes over),
    // --record-steps (M20, with --story-point: what the player then plays is written as a story step's lines; F4
    // stops and starts it: port/record_steps.h), --check-everything [quick] (M18: the data check, the scripts, the story
    // run and the sounds of tools/port/check/everything.txt, or quick.txt (the test audit), each a run of this exe; one
    // report, logs/check-everything.txt), --approve-screens <name>... | all (M25: script screenshots become the approved
    // copies they are compared with: port/screenshot.h), --try <file> (a set-up script, its `quit` lines left out,
    // then the player plays on; a throwaway Controller Pak).
    // A file with no switch: a ROM dropped on the exe (port/rom_setup.h).
    std::string romPath, scriptPath, playHere, loadSave;
    std::filesystem::path dropped;
    std::string tryPath;                 // --try <file>: a script file run as a lead-in (a throwaway Controller Pak), then the player plays on
    std::string storyRun, storyPoint;    // (M16) --story-run [from <step>] [to <step>] [slow]; --story-point <step> [profile <name>]
    bool storyRunSet = false;
    std::vector<std::string> approveScreens;   // (M25) --approve-screens <name>... | all (port/screenshot.h)
    bool checkData = false, skipSplash = false;
    bool checkEverything = false;        // (M18) --check-everything: the list's runs one after another, one report
    std::string checkList = "everything";   // --check-everything quick: tools/port/check/quick.txt (the test audit)
    bool recordSteps = false;            // (M20) --record-steps (with --story-point): recording once the player plays
    bool devKeys = false;                // --dev: the developer's keys (F2, F4 to F7, F9, F10) in a release build too (port/tools.h)
    float wideCamera = 0.0f;   // --wide-camera <f>: a test (stage H)
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--rom" && i + 1 < argc) {
            romPath = argv[++i];
        } else if (a == "--script" && i + 1 < argc) {
            scriptPath = argv[++i];
        } else if (a == "--story-run") {   // (M16) the story path played; its report in logs/story-run.txt; then out
            storyRunSet = true;
            while (i + 2 < argc && (std::string(argv[i + 1]) == "from" || std::string(argv[i + 1]) == "to")) {
                storyRun += std::string(" ") + argv[i + 1] + " " + argv[i + 2];
                i += 2;
            }
            if (i + 1 < argc && std::string(argv[i + 1]) == "slow") {   // (M17) at the game's speed, to watch (fast otherwise)
                storyRun += " slow";
                i++;
            }
        } else if (a == "--story-point" && i + 1 < argc) {   // (M16) a new game at that story point; the player takes over
            storyPoint = argv[++i];
            if (i + 2 < argc && std::string(argv[i + 1]) == "profile") {
                storyPoint += std::string(" profile ") + argv[i + 2];
                i += 2;
            }
        } else if (a == "--approve-screens" && i + 1 < argc) {   // (M25) <name>... | all: the shots become the approved copies
            while (i + 1 < argc && argv[i + 1][0] != '-') approveScreens.push_back(argv[++i]);
        } else if (a == "--check-data") {
            checkData = true;
        } else if (a == "--check-everything") {   // (M18) port/check_all.h, docs/CHECK_EVERYTHING.md
            checkEverything = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') checkList = argv[++i];   // [<list>]: quick
        } else if (a == "--record-steps") {   // (M20) port/record_steps.h
            recordSteps = true;
        } else if (a == "--dev") {
            devKeys = true;
        } else if (a == "--try" && i + 1 < argc) {
            tryPath = argv[++i];
        } else if (a == "--skip-splash") {
            skipSplash = true;
        } else if (a == "--play-here" && i + 3 < argc) {
            playHere = std::string(argv[i + 1]) + " " + argv[i + 2] + " " + argv[i + 3];
            i += 3;
            if (i + 2 < argc && argv[i + 1][0] != '-' && argv[i + 2][0] != '-') {   // the position in the cell
                playHere += std::string(" ") + argv[i + 1] + " " + argv[i + 2];
                i += 2;
                // and the height (may be negative: a number, not another switch)
                if (i + 1 < argc && (isdigit((unsigned char)argv[i + 1][0]) ||
                                     (argv[i + 1][0] == '-' && isdigit((unsigned char)argv[i + 1][1])))) {
                    playHere += std::string(" ") + argv[i + 1];
                    i += 1;
                }
            }
        } else if (a == "--load-save" && i + 1 < argc) {   // (M23) a new game, then that save loaded; the player takes over
            loadSave = argv[++i];
        } else if (a == "--wide-camera" && i + 1 < argc) {
            wideCamera = (float)atof(argv[++i]);
        } else if (std::error_code none; !a.empty() && a[0] != '-' && dropped.empty() && std::filesystem::is_regular_file(a, none)) {
            dropped = std::filesystem::absolute(a);
        }
    }
    std::string exeDir = ExeDir(argv[0]);
    // A player's start (no switches): the settings go beside the exe, wherever it was started from. A pin on the taskbar
    // or a ROM dropped on the exe can start it in another folder, even one of Windows' own, where libultraship's log
    // couldn't be made and the game didn't start. A folder that has the settings already stays (a developer's: the repo's).
    if (std::error_code none; (argc == 1 || (argc == 2 && devKeys) || !dropped.empty()) && !std::filesystem::exists(kConfigFile, none))
        std::filesystem::current_path(exeDir, none);
    if (checkData) {
        return RunCheckData(romPath, exeDir);
    }
    if (checkEverything) {   // (M18) this exe again for each run; the report: logs/check-everything.txt
        const std::string exe = ExePath(argv[0]);
        PortCheckAllHost host;
        host.run = [&](const std::string& kind, const std::string& what, int timeoutSeconds) {
            std::vector<std::string> args;
            if (kind == "data") args = {"--check-data"};
            else if (kind == "script") args = {"--script", what};
            else args = {"--story-run"};
            if (!romPath.empty()) args.insert(args.end(), {"--rom", std::filesystem::absolute(romPath).string()});
            return RunSelf(exe, args, timeoutSeconds);
        };
        std::string why;
        int r = Port_CheckEverything(exeDir, host, &why, checkList);
        std::string report = (std::filesystem::path(exeDir) / "logs" / "check-everything.txt").string();
        if (r == 2) StartupError("--check-everything: " + why, true);
        else printf("Ship Of Amann: check everything %s (%s)\n", r ? "FAILED" : "passed", report.c_str());
        return r;
    }

    // The port's own log (stub calls, CRASH, progress): logs/ship-of-amann-port.txt next to the exe.
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(exeDir) / "logs", ec);
    Port_OpenLog((std::filesystem::path(exeDir) / "logs" / "ship-of-amann-port.txt").string().c_str());
    // bug and crash reports (stage J, port/report.h): crashes/ and reports/ next to the exe
    Port_ReportSetPaths(exeDir, (std::filesystem::path(exeDir) / "logs" / "ship-of-amann-port.txt").string(),
                        Ship::Context::GetPathRelativeToAppDirectory("logs/" + kAppName + ".log"),
                        Ship::Context::GetPathRelativeToAppDirectory(kConfigFile),
                        "v" AMANN_VERSION " (" AMANN_BUILD ")");
    Port_SetCrashHandler(OnGameCrash);
    std::signal(SIGABRT, OnAbort);
#ifdef _WIN32
    _CrtSetReportHook(OnCrtReport);
#endif
    if (!loadSave.empty()) {   // (M23) the save looked for first, where the tools' load will (a path ending in .sav,
                               // else saves/library/<name>.sav): a wrong file is said before the game starts
        std::filesystem::path saveFile = Port_LaunchSaveFile(exeDir, loadSave);   // (port/launch.h)
        if (!std::filesystem::is_regular_file(saveFile, ec)) {
            StartupError("--load-save: there is no save " + saveFile.string() +
                         "\n\n(Give it a report's save.sav, or the name of a save in saves\\library.)", true);
            return 1;
        }
    }

    // The game needs the ROM: everything it shows and plays comes from it.
    std::string romError;
    if (storyRunSet) {   // (M16) the run as a script of its own (story-run's lines: port/story.h)
        std::error_code ec;
        std::filesystem::create_directories(exeDir + "/logs", ec);
        scriptPath = exeDir + "/logs/story-run-script.txt";
        std::ofstream(scriptPath) << Port_LaunchStoryRunText(storyRun);
    }
    // what the switches start (the test audit's item 6: port/launch.h, shared with the Linux check and its data checks)
    PortLaunch launch;
    launch.script = scriptPath;
    launch.storyPoint = storyPoint;
    launch.recordSteps = recordSteps;
    launch.tryPath = tryPath;
    launch.playHere = playHere;
    launch.loadSave = loadSave;
    launch.dev = devKeys;
    if (Port_LaunchDevKeys(launch)) Port_ToolsSetDevKeys(true);   // (a debug build has them anyway)
    Port_Log("keys: F11 the report, F12 a screenshot%s", Port_ToolsDevKeys() ? "; the developer's: F2 the panel, F4 a story step, F5 turbo, F6 skip, "
             "F7 the battle won or lost, F9 / F10 quick save / load" : " (the developer's keys off: --dev)");
    bool box = Port_LaunchBox(launch);   // a player is there to read a box
    sScriptRun = !scriptPath.empty();
    if (!Port_GameFolderReady(exeDir, &romError)) {   // (started from inside the zip, or a folder it can't write to)
        StartupError(Port_BoxText(romError), box);
        return 1;
    }
    const PortRomAsk* ask = nullptr;   // (no one to ask: a missing ROM is an error)
#ifdef _WIN32
    const PortRomAsk player{RomBox, RomPick};
    if (box) ask = &player;
#endif
    if (!Port_RomFind(romPath, exeDir, dropped, ask, &romError)) {
        if (!romError.empty()) StartupError(Port_BoxText(romError), box);
        return 1;   // (empty: the player chose to quit)
    }
    if (Port_FillData(&romError) < 0) {   // the game's global tables, from the ROM
        StartupError("The ROM's data couldn't be read: " + romError, box);
        return 1;
    }
    if (!approveScreens.empty()) {   // (M25: no game: the files copied, then out)
        Port_ScreenshotSetFolder((std::filesystem::path(exeDir) / "screens").string());
        std::string why;
        int n = Port_ScreenshotApprove(approveScreens, &why);
        Port_Log("approve-screens: %d approved%s%s", n, why.empty() ? "" : "; ", why.c_str());
        std::cout << "Ship Of Amann: " << n << " screenshot(s) approved" << (why.empty() ? "" : "; " + why) << std::endl;
        return why.empty() ? 0 : 1;
    }

    std::shared_ptr<Ship::Context> context;
    try {
        context = StartLibultraship(exeDir, scriptPath.empty());
    } catch (const std::exception& e) {
        StartupError(std::string("The game's window and sound (libultraship) failed to start: ") + e.what(), box);
        return 1;
    }
    sLusHandler = true;
    auto window = std::dynamic_pointer_cast<Fast::Fast3dWindow>(context->GetChildren().GetFirst<Ship::Window>());

    // One game retrace per frame drawn, and libultraship's frame limiter holds the frames to 60 a second: the
    // N64's (NTSC) retrace rate, which sets the game's speed (each controller read is one tick of game time).
    window->SetTargetFps(60);

    // The Controller Pak (port 1): saves/controller-pak-1.mpk next to the exe, made on the first save; a script gets
    // an empty pak of its own (saves/script-pak-1.mpk, port/contpak.h)
    // (play-here: the script's pak too: a warp skips the story's flags, so its saves must not reach the player's pak;
    // --load-save too (M23): the save may be another player's, and start-game needs the empty pak's title, without
    // CONTINUE: with the player's pak its presses took CONTINUE and loaded the newest autosave; and the story points
    // and --try, whose lead-ins start with start-game too)
    std::string pakPath = Port_ContPakPath(exeDir, Port_LaunchThrowawayPaks(launch));
    std::string pakWhy;
    if (Port_ContPakOpen(pakPath, &pakWhy)) Port_Log("Controller Pak: %s", pakPath.c_str());
    else Port_Log("Controller Pak: %s", pakWhy.c_str());
    // O2: the autosaves' own pak (saves/autosave-pak.mpk): the autosave never touches the player's file
    std::string autoPath = Port_ContPakAutoPath(exeDir, Port_LaunchThrowawayPaks(launch));
    if (Port_ContPakOpenAuto(autoPath, &pakWhy)) Port_Log("Autosave Pak: %s", autoPath.c_str());
    else Port_Log("Autosave Pak: %s", pakWhy.c_str());
    // screenshots (a script's `screenshot`, F12): screens/ next to the exe (port/screenshot.h)
    Port_ScreenshotSetFolder((std::filesystem::path(exeDir) / "screens").string());
    Port_AudioDumpSetFolder((std::filesystem::path(exeDir) / "audio").string());   // WAV dumps (A6 S4)
    Port_ToolsSetSaveFolder((std::filesystem::path(exeDir) / "saves" / "library").string().c_str());   // T5
    Port_SavePictureSetFolder((std::filesystem::path(exeDir) / "saves" / "pictures").string());   // U58: the saves' sharp pictures
    Port_StorySetDir(exeDir);   // (M16: logs/story-run.txt)
    Port_RecordStepsSetDir(exeDir);   // (M20: logs/recorded-step.txt)

    {   // the script, or the lead-in of --story-point, --try, --play-here or --load-save (port/launch.h): its lines run as a
        // script's, then the player takes over (and the splash screens are skipped)
        std::string why;
        if (!Port_LaunchLoad(launch, &skipSplash, &why)) {
            Port_Log("%s", why.c_str());
            std::cerr << "Ship Of Amann: " << why << std::endl;
            return 1;
        }
    }

    // Boot: the init thread sets everything up and starts the game's threads, which run their set-up now.
    Port_Log("boot: starting");
    bootproc();
    if (!Port_GameBooted()) {
        StartupError("The game didn't finish starting (boot: the init thread didn't finish). The log is in logs/.", box);
        return 1;
    }
    {   // the pad's layout (stage I), after osContInit has loaded the saved mappings
        auto deck = context->GetChildren().GetFirst<Ship::ControlDeck>();
        auto padCvars = context->GetChildren().GetFirst<Ship::ConsoleVariable>();
        if (deck && padCvars) MigratePadLayout(*deck, *padCvars);
    }
    OSSched* sched = Port_GameScheduler();
    // The game's frames are drawn by the graphics handler, inside the retrace (port/gfx_draw.h). A scripted run also
    // walks every frame's display list (A5 G1; checked at the script's end). Audio tasks: port/audio_out.h (A6).
    Port_DrawStart(window, !scriptPath.empty());
    Port_SchedSetHandlers(sched, Port_DrawTask, Port_AudioTask);
    // Sound (A6 S3): to libultraship's audio player; the latency target from the config (CVar gAmannAudioLatency,
    // frames at 44100 Hz; port/audio_out.h). A scripted run paces the game's sound by its own clock.
    {
        static const Port_AudioSink sink = {SinkBuffered, SinkPlay};
        Port_AudioOutSetSink(&sink);
        auto vars = context->GetChildren().GetFirst<Ship::ConsoleVariable>();
        int32_t latency = vars ? vars->GetInteger("gAmannAudioLatency", kAudioOutTarget) : kAudioOutTarget;
        Port_AudioOutSetTarget(latency);
        auto audio = context->GetChildren().GetFirst<Ship::Audio>();
        auto player = audio ? audio->GetAudioPlayer() : nullptr;
        const bool plays = player && player->IsInitialized() && audio->GetCurrentAudioBackend() != Ship::AudioBackend::NUL;
        Port_Log("audio: output %s, %d Hz, latency target %d frames",
                 plays ? "libultraship's player, ready" : "NONE: the sound couldn't be started (paced by the clock)",
                 player ? player->GetSampleRate() : 0, latency);
    }
    // The 2D texture filter (stage F; port/image2d.h): the setting from the config (0 smooth, 1 sharp, 2 crisp,
    // 3 upscaled: the default since 2026-11-23; a config that has the line keeps its own).
    auto cvars2d = context->GetChildren().GetFirst<Ship::ConsoleVariable>();
    if (cvars2d) {
        // (U46: a script runs with the defaults and never saves: before, a script that changed a setting wrote it into the
        // player's config, and the next script started from it: check everything's `menus` failed after `mouse-menus`)
        bool scripted = Port_EnhanceIsScripted();
        Port_Image2DSetAsyncUpscale(!scripted);   // (U88) a menu's upscaled pictures made by a helper thread (a script: at once)
        Port_Image2DSetSetting(scripted ? kPortImage2DDefault
                                        : (Port_Image2DFilter)cvars2d->GetInteger("gAmann2DFilter", kPortImage2DDefault));
        // the options menu's line writes the setting to the config (stage G); the CVar is saved with the others
        static std::shared_ptr<Ship::ConsoleVariable> sCvars2d = cvars2d;
        // (libultraship writes the CVars to the config only when asked: Save() after each change, so a setting
        // survives a crash or a closed window; found in H2 when none of them had been saved)
        Port_Image2DSetSaver([](Port_Image2DFilter f) {
            if (Port_EnhanceIsScripted()) return;   // (U46)
            sCvars2d->SetInteger("gAmann2DFilter", f);
            sCvars2d->Save();
        });
        // the picture's shape (stage H): the options line's flip is saved and applied at once
        Port_PictureSetSaver([](Port_PictureShape s) {   // (Q46: the test command only; nothing saved)
            ApplyPicture(*sCvars2d, s);
        });
        // sprinting (port/sprint.h, stage I0): allowed unless the CVar says no (the options line, stage I3); off
        // until the key
        // OLD CONTROLLERS (port/old_pads.h, U87): SDL's DirectInput off unless the CVar says on; set before the game's
        // osContInit starts SDL's controllers (a script: off, as the default)
        Port_OldPadsSet(!scripted && sCvars2d->GetInteger("gAmannOldControllers", 0) != 0);
        SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, Port_OldPadsOn() ? "1" : "0");
        Port_Log("controls: old controllers (DirectInput) %s", Port_OldPadsOn() ? "on" : "off");
        Port_OldPadsSetSaver([](bool on) {
            if (Port_EnhanceIsScripted()) return;
            sCvars2d->SetInteger("gAmannOldControllers", on ? 1 : 0);
            sCvars2d->Save();
        });
        // the mouse in menus (port/mouse_menu.h, U45): on unless the CVar says no (the Controls page's line)
        Port_MouseMenuSetEnabled(scripted || sCvars2d->GetInteger("gAmannMouseMenus", 1) != 0);
        Port_MouseMenuSetSaver([](bool on) {
            if (Port_EnhanceIsScripted()) return;   // (U46)
            sCvars2d->SetInteger("gAmannMouseMenus", on ? 1 : 0);
            sCvars2d->Save();
        });
        // BUTTON ICONS (port/button_icons.h, U50, Q61): ORIGINAL (the N64's icons) unless the CVar says yours;
        // a script starts at ORIGINAL and never saves it (U46g)
        Port_ButtonIconsSetEnabled(!scripted && sCvars2d->GetInteger("gAmannButtonIcons", 0) != 0);
        Port_ButtonIconsSetSaver([](bool on) {
            if (Port_EnhanceIsScripted()) return;
            sCvars2d->SetInteger("gAmannButtonIcons", on ? 1 : 0);
            sCvars2d->Save();
        });
        // MUSIC (port/music_new.h, 2026-12-14): NEW unless the CVar says ORIGINAL (the OGGs in the music folder next to
        // the exe); a script starts at ORIGINAL and never saves it (U46g)
        Port_MusicInit(exeDir.c_str());
        // (PORT_MUSIC_NEW_SHOWN 0, 2026-12-14: hidden while the songs are placed by hand: only gAmannMusicTest plays them)
        Port_MusicSet(!scripted && (PORT_MUSIC_NEW_SHOWN ? sCvars2d->GetInteger("gAmannMusicNew", 1)
                                                          : sCvars2d->GetInteger("gAmannMusicTest", 0)) != 0);
        Port_MusicSetSaver([](bool on) {
            if (Port_EnhanceIsScripted()) return;
            if (!PORT_MUSIC_NEW_SHOWN) return;   // (hidden: nothing flips it, nothing saved)
            sCvars2d->SetInteger("gAmannMusicNew", on ? 1 : 0);
            sCvars2d->Save();
        });
        // INVENTORY (U98, Q89): SECTIONS unless the CVar says ORIGINAL; a script starts at ORIGINAL and never saves it
        Port_InvSectionsSet(!scripted && sCvars2d->GetInteger("gAmannInvSections", 1) != 0);
        Port_InvSectionsSetSaver([](bool on) {
            if (Port_EnhanceIsScripted()) return;
            sCvars2d->SetInteger("gAmannInvSections", on ? 1 : 0);
            sCvars2d->Save();
        });
        // RUN SPEED (U96): FASTER unless the CVar says ORIGINAL; a script starts at ORIGINAL and never saves it (U46g)
        Port_RunSpeedSet(!scripted && sCvars2d->GetInteger("gAmannRunSpeed", 1) != 0);
        Port_RunSpeedSetSaver([](bool faster) {
            if (Port_EnhanceIsScripted()) return;
            sCvars2d->SetInteger("gAmannRunSpeed", faster ? 1 : 0);
            sCvars2d->Save();
        });
        Port_SprintSetAllowed(scripted || sCvars2d->GetInteger("gAmannSprint", 1) != 0);
        Port_SprintSetSaver([](bool allowed) {
            if (Port_EnhanceIsScripted()) return;   // (U46)
            sCvars2d->SetInteger("gAmannSprint", allowed ? 1 : 0);
            sCvars2d->Save();
        });
        // the enhancements (port/enhance.h, stage L0): each row's setting from its CVar (0 ORIGINAL, the default); a
        // script leaves them ORIGINAL (Port_ScriptLoad) and never saves; the options page's steps are saved at once
        if (!Port_EnhanceIsScripted())
            for (u8 i = 0; i < PORT_ENH_COUNT; i++) {
                const PortEnhanceDef* row = Port_EnhanceDef(i);
                int level = sCvars2d->GetInteger(row->cvar, 0);
                if (level != 0) Port_EnhanceLoaded(i, (u8)(level > 0 && level < 256 ? level : 0));   // N10: both sets
            }
        Port_EnhanceSetSaver([](const char* cvar, int level) {
            if (Port_EnhanceIsScripted()) return;   // (U46: "never saves", now held to)
            sCvars2d->SetInteger(cvar, level);
            sCvars2d->Save();
        });
        // MASTER and AMBIENCE (port/volume.h): from the config, unless a script runs (its sound stays the game's)
        if (!Port_EnhanceIsScripted())
            Port_VolumeLoaded(sCvars2d->GetFloat("gAmannVolMaster", 1.0f), sCvars2d->GetFloat("gAmannVolAmbience", 1.0f));
        Port_VolumeSetSaver([](float master, float ambience) {
            if (Port_EnhanceIsScripted()) return;   // (U46a: a script's slider drags never reach the player's config)
            sCvars2d->SetFloat("gAmannVolMaster", master);
            sCvars2d->SetFloat("gAmannVolAmbience", ambience);
            sCvars2d->Save();
        });
    }
    Port_Log("2D filter: %s; picture %s", Port_Image2DFilterName(Port_Image2DGetSetting()),
             Port_PictureIsWide() ? "wide" : "4:3");

    // the splash skip: the switch, or the config; in a script only when it asks (`skip-splash`) or the switch is given
    // (K11g; the recorded scripts' timing and sound dumps include the splash)
    if (!scriptPath.empty()) Port_SetSkipSplash(skipSplash || Port_ScriptSkipSplash());
    else if (cvars2d) Port_SetSkipSplash(skipSplash || cvars2d->GetInteger("gAmannSkipSplash", 0));
    if (Port_SkipSplash()) Port_Log("splash screens skipped");
    if (wideCamera > 0.0f) {
        Port_PictureSetCameraOverride(wideCamera);
        Port_Log("wide camera factor fixed at %.3f (test)", wideCamera);
    }
    Port_GameStatus status;
    Port_GetGameStatus(&status);
    Port_Log("boot: done (app state %d, heap used %u KB, free %u KB)", status.appState, status.heapUsed / 1024,
             status.heapFree / 1024);

    // Each frame: the window's events, then one retrace of the game: its threads build a frame, which the graphics
    // handler draws (with libultraship's GUI over it). A retrace with no game frame still draws the GUI.
    int lastAppState = status.appState;
    int lastGameState = -1;
    int lastTitleMenu = -1;
    u32 lastButtons = 0;
    int buttonLines = 0;
    auto started = std::chrono::steady_clock::now();
    auto deck = context->GetChildren().GetFirst<Ship::ControlDeck>();
    bool panelShown = false;   // (the cursor shown last frame: the F2 panel, or a menu's mouse; U45)
    bool wasCaptured = false;
    Port_WatchdogStart(10);    // (P5, J4: a frame not finished for 10 seconds writes a freeze report)
    // The frame-time log (AMANN_FRAME_LOG=1; the menus' dim, 2026-11-10): each retrace in the pause states (the pause
    // menu, a shop, the trainer, the battle results: game states 5-8) and the 60 before and after, one line each: the
    // time since the last retrace began, the game's part (its threads and the draw), the draw (with the present),
    // frames drawn and dropped, the game state and the paused picture's tint.
    static const bool frameLog = getenv("AMANN_FRAME_LOG") != nullptr;
    // (with each line the frame read back at 80x60, written to logs/frame-thumbs.bin: per frame the retrace (u32) and
    // 80x60 RGBA5551 pixels, top row first; the menus' flash, 2026-11-10)
    struct FrameLogEntry {
        std::string line;
        u32 retrace;
        std::vector<u16> thumb;
    };
    std::vector<FrameLogEntry> frameLogBefore;   // the last 60 lines outside the pause states
    FILE* frameThumbs = frameLog ? fopen((std::filesystem::path(exeDir) / "logs" / "frame-thumbs.bin").string().c_str(), "wb") : nullptr;
    auto frameLogWrite = [&](const FrameLogEntry& e) {
        Port_Log("%s", e.line.c_str());
        if (frameThumbs && e.thumb.size() == (size_t)(kPortThumbW * kPortThumbH)) {
            fwrite(&e.retrace, sizeof e.retrace, 1, frameThumbs);
            fwrite(e.thumb.data(), sizeof(u16), e.thumb.size(), frameThumbs);
            fflush(frameThumbs);
        }
    };
    int frameLogAfter = 0;                     // lines still to log after leaving them
    auto frameLogLast = std::chrono::steady_clock::now();
    Port_DrawCounts frameLogDraws = Port_GetDrawCounts();
    while (window->IsRunning()) {
        auto loopStart = std::chrono::steady_clock::now();
        Port_SetPhase("libultraship's events");
        window->HandleEvents();
        context->Tick();
        // With the DirectX window libultraship takes only a pad's coming and going from SDL's queue; every move of a stick
        // and every button stayed in it. It holds 65,535: a few minutes of play filled it, SDL dropped whatever came
        // next, and a pad that went to sleep or was unplugged after that was never heard of again until the next start.
        SDL_FlushEvents(SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_JOYSTICK_UPDATE_COMPLETE);
        SDL_FlushEvents(SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP);
        SDL_FlushEvents(SDL_EVENT_GAMEPAD_REMAPPED, SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED);
        {   // The mouse (layout 3, port/pad.h): walking free its movement turns the camera, captured (the cursor
            // hidden); with the F2 panel showing it is not captured (the panel stays usable) and turns the camera
            // unless the cursor is over the panel (first try: no mouse look at all with the panel, Jeremy: "the mouse
            // doesn't move the camera"). In menus, conversations and combat it is let go: the left button is A, the
            // right C-down. Not while libultraship's own windows have the mouse.
            Ship::Coords delta = window->GetMouseDelta();
            bool panel = sDebugPanel && sDebugPanel->IsVisible();
            bool walking = Port_PadFreeWalking();
            bool noteBox = Port_ReportNoteBoxOpen();   // (U59) F11's "what happened?" box: the pointer up, the mouse its
            bool capture = walking && !panel && !noteBox;
            // Asserted every frame, not only when our rule changes: libultraship lets the mouse go by itself on Escape
            // and F1 (Gui::DrawMenu -> UpdateMouseCapture) and toggles it on Scroll Lock, which left the cursor free
            // while walking until something else changed (I5, third round: "the bool flips").
            if (capture != window->IsMouseCaptured()) {
                window->SetMouseCapture(capture);
                delta = { 0, 0 };   // (the jump of the capture's start or end)
            }
            // The cursor (U45, Q48): shown with the F2 panel, or while a menu has the mouse (port/mouse_menu.h: the
            // pointer clicks the entry it is on); else hidden. libultraship's idle timer (hide after 3 s, show on a
            // move) is held off by forcing, and the shown state is set here when it changes (a capture's end shows it).
            window->SetForceCursorVisibility(true);
            // (U84, Jeremy 2026-12-01: turning the pad on hid the pointer, turning it off didn't bring it back): the pointer
            // shows while the mouse and keyboard are the device in use (the mouse moving makes them so; a pad's button or
            // a pad connecting makes the pad so, port/controls_help.h), and its state is asserted again every 15 frames
            // and whenever the device changes, not only when our own rule changes (something else hid it)
            static Ship::Coords lastPos = {-1, -1};
            {
                Ship::Coords now = window->GetMousePos();
                if (!capture && lastPos.x >= 0 && (std::abs(now.x - lastPos.x) > 2 || std::abs(now.y - lastPos.y) > 2))
                    Port_ControlsSetDevice(0);
                lastPos = now;
            }
            static int cursorDevice = -1;
            static u32 cursorFrames = 0, cursorAway = 0;
            // (U85, Jeremy's report 2026-12-01-165302: still no pointer after the pad went. His MOUSE IN MENUS was off,
            // which turned the menus' mouse off altogether; Jeremy: it is "simply a setting to show the mouse WHEN the
            // gamepad is on"): a menu always takes the mouse; the pointer shows with the mouse and keyboard in use,
            // and with the pad in use only when MOUSE IN MENUS is on
            bool wantCursor = !capture && (panel || noteBox ||
                              (Port_MouseMenuShown() && (Port_ControlsDevice() == 0 || Port_MouseMenuEnabled())));
            // (B133) With the mouse and keyboard in use, a battle, a conversation or a scene keeps the pointer in the window
            // while it is hidden (nobody sees it leave, and the next click went to another program), a battle also while it
            // aims; the menus let it go (the title bar, another screen), and Alt+Tab always does. Coming back, it is put
            // where it is seen. A script's run and a pad's player have their pointer left alone.
            const bool mouseInUse = Port_ControlsDevice() == 0 && !Port_ScriptActive();
            const int gameState = status.appState == 1 ? status.gameState : -1;   // (port/boot.h)
            const bool battle = gameState == 2, playing = battle || gameState == 1 || gameState == 12 || gameState == 14;
            if (PointerKeepIn(mouseInUse && !capture && !panel && !noteBox && playing && (battle || !wantCursor), capture))
                lastPos = window->GetMousePos();   // (not the player's move)
            if (wantCursor && !panelShown && mouseInUse && PointerComeBack(cursorAway)) {
                lastPos = window->GetMousePos();
                Port_MousePlaced();
            }
            cursorAway = wantCursor ? 0 : cursorAway + 1;
            if (wantCursor != panelShown || capture != wasCaptured || Port_ControlsDevice() != cursorDevice ||
                ++cursorFrames % 15 == 0) {
                if (!capture) PointerVisible(*window, wantCursor);
                panelShown = wantCursor;
                cursorDevice = Port_ControlsDevice();
            }
            wasCaptured = capture;
            if (!Port_ScriptActive()) {   // the pointer in the game's screen pixels, and the wheel (a script sets its own)
                Ship::Coords pos = window->GetMousePos();
                float gx, gy;
                Port_MouseWindowToGame(pos.x, pos.y, (int)window->GetWidth(), (int)window->GetHeight(), &gx, &gy);
                Port_MouseSetPointer(capture ? -1000.0f : gx, capture ? -1000.0f : gy);
                Ship::CoordsF wheel = window->GetMouseWheel();
                if (!capture && wheel.y != 0.0f) Port_MouseAddWheel(wheel.y);
            }
            bool overGui = !capture && deck && deck->MouseGameInputBlocked();
            {   // (2026-11-25, Jeremy: switching between the pad and the mouse, no input reached the game any more)
                // libultraship's input blocks and the ImGui windows that hold the input, when they change: always since
                // U62 (2026-11-27: on the title's name entry no click and no key reached the game for two minutes, the
                // pointer still moving the key; the F11 box's focus freed it). The window under the pointer only with
                // AMANN_MOUSE_LOG (it changes at every edge); at most 300 lines a run.
                static const bool blockLog = getenv("AMANN_MOUSE_LOG") != nullptr;
                static int blockLines = 0;
                if (deck && blockLines < 300) {
                    ImGuiContext* ctx = ImGui::GetCurrentContext();
                    // (the game's own window active at each click doesn't block: not logged, U63)
                    std::string active = ctx && ctx->ActiveIdWindow && strcmp(ctx->ActiveIdWindow->Name, "Main Game") ? ctx->ActiveIdWindow->Name : "-";
                    std::string hovered = !blockLog ? "(AMANN_MOUSE_LOG)" : ctx && ctx->HoveredWindow ? ctx->HoveredWindow->Name : "-";
                    std::string focused = ctx && ctx->NavWindow ? ctx->NavWindow->Name : "-";
                    char state[512];
                    int osFocus = -1;   // (the window has Windows' focus: keys and pads go to the window in front)
#ifdef _WIN32
                    if (sPointer.hwnd) osFocus = GetForegroundWindow() == sPointer.hwnd;
#endif
                    char focusText[16];
                    snprintf(focusText, sizeof focusText, "%s", osFocus < 0 ? "?" : osFocus ? "yes" : "NO");
                    snprintf(state, sizeof state, "window in front %s; keys %d, pad %d, mouse %d; active '%s', hovered '%s', focused '%s', modal %d", focusText,
                             (int)deck->KeyboardGameInputBlocked(),
                             (int)deck->GamepadGameInputBlocked(), (int)deck->MouseGameInputBlocked(), active.c_str(),
                             hovered.c_str(), focused.c_str(), ImGui::GetTopMostPopupModal() != NULL);
                    static std::string last;
                    if (last != state) {
                        last = state;
                        blockLines++;
                        Port_Log("input blocks: %s", state);
                    }
                }
            }
            bool look = walking && !overGui && !noteBox;
            bool forGame = (capture || !overGui) && !noteBox;
            bool left = forGame && window->GetMouseState(Ship::LUS_MOUSE_BTN_LEFT);
            bool right = forGame && window->GetMouseState(Ship::LUS_MOUSE_BTN_RIGHT);
            Port_PadSetMouse(left, right, look, look ? delta.x : 0, look ? delta.y : 0);
            // (U46f) Jeremy's pointer pictures for a menu's pointer (pressed while the left button is down)
            PointerShow(exeDir, (int)window->GetHeight(), wantCursor && !panel, left);
        }
        {   // (S11) the controls pop-up: the pad's View or the keyboard's Tab (the N64's button word has no bit for
            // them), and which device was used last for its labels. The keyboard: libultraship's last key down
            // (the window's; -1 when none is held); the pad: any button or a stick pushed past half.
            int device = -1;
            int32_t key = window->GetLastScancode();
            bool keyboardFree = !(deck && deck->KeyboardGameInputBlocked());
            bool view = keyboardFree && key == (int32_t)Ship::KbScancode::LUS_KB_TAB;
            if (key != -1 && keyboardFree) device = 0;
            if (deck) {
                // (U78, Jeremy: "The details only changes to X when you are pressing the gamepad buttons when it should
                // change when the controller connects"): a pad connecting shows its labels at once; the last one going
                // shows the keyboard's (a key or a button pressed after still decides, as before)
                static size_t padsBefore = (size_t)-1;
                size_t pads = deck->GetConnectedPhysicalDeviceManager()->GetConnectedSDLGamepadsForPort(0).size();
                if (padsBefore == (size_t)-1) {   // (a pad already there at the start: its labels; a key press changes them)
                    if (pads > 0) device = 1;
                } else if (pads != padsBefore) {
                    if (pads > padsBefore) device = 1;
                    else if (pads == 0) device = 0;
                    Port_Log("controls: %zu pad(s) connected: %s labels", pads, device == 1 ? "the pad's" : device == 0 ? "the keyboard's" : "the same");
                    Port_ControlsPadChanged(pads > padsBefore);   // (U83) the note over the screen
                }
                padsBefore = pads;
                for (auto& [id, pad] : deck->GetConnectedPhysicalDeviceManager()->GetConnectedSDLGamepadsForPort(0)) {
                    if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK)) view = true;
                    bool used = false;
                    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && !used; b++)
                        used = SDL_GetGamepadButton(pad, (SDL_GamepadButton)b);
                    for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT && !used; a++) {
                        int v = SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)a);
                        used = v > 16384 || v < -16384;
                    }
                    if (used) device = 1;
                }
            }
            Port_ControlsInput(view, device);
            // (the screen: kept on for half an hour after a key, a pad or the mouse was last used)
            static u32 idle = 0;   // (frames)
            static Ship::Coords idleAt = {0, 0};
            Ship::Coords mouseAt = window->GetMousePos();
            idle = device != -1 || mouseAt.x != idleAt.x || mouseAt.y != idleAt.y ? 0 : idle + 1;
            idleAt = mouseAt;
            bool inFront = false;
#ifdef _WIN32
            inFront = sPointer.hwnd && GetForegroundWindow() == sPointer.hwnd;
#endif
            AskWindows(inFront && scriptPath.empty(), idle < 30 * 60 * 60);   // (a test run asks for nothing)
        }
        // The frame (port/run_frame.h, shared with the Linux check): a scripted run's input before each retrace, then its
        // retraces (T1 turbo, L9's conversation skip: n retraces, only the last drawn); the window closes when the script
        // ends. The frame in which it ends still runs (its last commands may have asked for something of it: a screenshot).
        std::chrono::steady_clock::time_point retraceStart, retraceEnd;
        PortFrameHooks hooks;
        hooks.beforeRetrace = [&](int i, int n) {
            if (i == 0) {
                // a script's `render <height>` (stage F): the frame drawn that high (4:3) whatever the window, through
                // libultraship's "advanced resolution" CVars (Fast3dGui applies them each frame); 0 is the window's size
                int renderHeight;
                if (cvars2d && Port_Image2DTakeRenderHeight(&renderHeight)) {
                    cvars2d->SetInteger("gAdvancedResolution.VerticalResolutionToggle", renderHeight ? 1 : 0);
                    if (renderHeight) cvars2d->SetInteger("gAdvancedResolution.VerticalPixelCount", renderHeight);
                    Port_Log("draw: frames %s", renderHeight ? (std::to_string(renderHeight) + " high").c_str() : "at the window's size");
                }
            }
            Port_DrawSetSkip(i < n - 1);   // (the draw side skips all but the frame's last retrace)
            if (i == n - 1) retraceStart = std::chrono::steady_clock::now();
        };
        hooks.afterRetrace = [&](u32 retrace) {
            Port_DrawEndRetrace(retrace);
            retraceEnd = std::chrono::steady_clock::now();
        };
        bool scriptEnded = !Port_RunFrame(sched, &status, hooks);

        // Progress for the log: every change of app state, and a summary every 10 seconds of retraces.
        if (frameLog) {
            Port_DrawCounts d = Port_GetDrawCounts();
            char line[300];
            snprintf(line, sizeof line,
                     "frame %u: %.1f ms since the last, game %.1f ms (draw %.1f), drawn %u dropped %u, state %d, tint %d, "
                     "brightness %.3f fade %d, trek %d, pause menu %d",
                     sched->retraceCount, std::chrono::duration<float, std::milli>(loopStart - frameLogLast).count(),
                     std::chrono::duration<float, std::milli>(retraceEnd - retraceStart).count(), d.lastDrawMs,
                     d.drawn - frameLogDraws.drawn, d.dropped - frameLogDraws.dropped, status.gameState, status.pauseTint,
                     status.brightness, status.fadeMode, status.trekState, status.pauseMenuState);
            FrameLogEntry entry{line, sched->retraceCount, Port_DrawThumb()};
            frameLogLast = loopStart;
            frameLogDraws = d;
            bool paused = status.appState == 1 && status.gameState >= 5 && status.gameState <= 8;
            if (paused) {
                for (const FrameLogEntry& e : frameLogBefore) frameLogWrite(e);
                frameLogBefore.clear();
                frameLogWrite(entry);
                frameLogAfter = 60;
            } else if (frameLogAfter > 0) {
                frameLogWrite(entry);
                frameLogAfter--;
            } else {
                frameLogBefore.push_back(std::move(entry));
                if (frameLogBefore.size() > 60) frameLogBefore.erase(frameLogBefore.begin());
            }
        }
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        Port_DrawCounts draws = Port_GetDrawCounts();
        Port_DebugSetFrame({status, sched->retraceCount, sched->taskCount, secs > 0 ? sched->retraceCount / secs : 0,
                            draws.drawn, draws.dropped, draws.guiOnly});
        if (status.appState != lastAppState) {
            Port_Log("retrace %u: app state %d -> %d", sched->retraceCount, lastAppState, status.appState);
            lastAppState = status.appState;
        }
        if (status.appState == 1 && status.gameState != lastGameState) {
            Port_Log("retrace %u: game state %d -> %d", sched->retraceCount, lastGameState, status.gameState);
            lastGameState = status.gameState;
        }
        if (status.titleMenu != lastTitleMenu) {
            Port_Log("retrace %u: title menu %d -> %d", sched->retraceCount, lastTitleMenu, status.titleMenu);
            lastTitleMenu = status.titleMenu;
        }
        if (status.buttons != lastButtons) {   // input reaching the game (at most 200 lines a run)
            if (buttonLines < 200) Port_Log("retrace %u: buttons 0x%08X", sched->retraceCount, status.buttons);
            buttonLines++;
            lastButtons = status.buttons;
        }
        if (sched->retraceCount % 600 == 0) {
            Port_Log("retrace %u (%.1f s, %.1f a second): app state %d, ticker %u, tasks %u, heap used %u KB; "
                     "frames drawn %u, dropped %u, GUI only %u",
                     sched->retraceCount, secs, sched->retraceCount / secs, status.appState, status.ticker,
                     sched->taskCount, status.heapUsed / 1024, draws.drawn, draws.dropped, draws.guiOnly);
            Port_Image2DReport();
        }
        if (scriptEnded) break;
        if (Port_QuitTake()) {   // (S9) Quit Game: the shutdown below, as closing the window
            Port_Log("quit: the player chose Quit Game");
            break;
        }
    }
    Port_WatchdogStop();
    PointerKeepIn(false, false);
    AskWindows(false, false);
#ifdef _WIN32
    // F11 reports written this run: their folder opens now, so the player sees what to send (Q46b; not after a script,
    // whose `report` lines (M23) are a test's, with nobody there to send them)
    if (Port_ReportsThisRun() > 0 && scriptPath.empty())
        ShellExecuteA(nullptr, "open", (std::filesystem::path(exeDir) / "reports").string().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
    Port_DrawCounts draws = Port_GetDrawCounts();
    Port_Log("window closed after %u retraces; frames drawn %u, dropped %u, GUI only %u, twice in a retrace %u",
             sched->retraceCount, draws.drawn, draws.dropped, draws.guiOnly, draws.twice);
    int exitCode = 0;
    if (!scriptPath.empty()) {
        exitCode = (Port_ScriptActive() || Port_ScriptFailures()) ? 1 : 0;   // still running: closed early
        Port_Log("script %s", exitCode ? "FAILED" : "passed");
        printf("Ship Of Amann: script %s (log: logs/ship-of-amann-port.txt)\n", exitCode ? "FAILED" : "passed");
    }
    Port_CloseLog();

    // Destroying the Context saves the window and config and shuts every component down.
    sLusHandler = false;
    window.reset();
    context.reset();
    return exitCode;
}
