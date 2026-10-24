// Gwernia Reborn: start libultraship, open the window, run empty frames until it is closed.
//
// libultraship 2.0.0.0 ("epoch 2") builds the engine as a tree of components under a Context.
// This adds the same components, in the same order, as Context::CreateDefaultInstance, but passes
// each one the components it depends on (the window needs Config and ConsoleVariable at Init, the
// control deck needs the window), which CreateDefaultInstance cannot do for a caller-made window.
// No game code yet: that comes in T4.

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "fast/Fast3dWindow.h"
#include "libultraship/controller/controldeck/ControlDeck.h"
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
#include "ship/thread/ThreadPool.h"
#include "ship/window/FileDrop.h"

#include "check_data.h"
#include "port/rom.h"
#include "port/data_image.h"

#ifdef _WIN32
#include <windows.h>
#endif
#include <filesystem>

namespace {

// The window title is the Context's short name.
const std::string kAppName = "Gwernia Reborn";
const std::string kConfigFile = "gwernia-reborn.cfg.json";

std::shared_ptr<Ship::Context> StartLibultraship() {
    auto context = Ship::Context::CreateInstance(kAppName, kAppName);
    // Neither CreateInstance nor CreateDefaultInstance marks the Context initialized, but the GUI
    // requires it when the window starts. Context has nothing else to initialize.
    context->Init();
    auto& children = context->GetChildren();

    auto logger = std::make_shared<Ship::Logger>(
        kAppName, Ship::Context::GetPathRelativeToAppDirectory("logs/" + kAppName + ".log"));
    children.Add(logger);
    logger->Init();

    auto config = std::make_shared<Ship::Config>(Ship::Context::GetPathRelativeToAppDirectory(kConfigFile));
    children.Add(config);
    auto cvars = std::make_shared<Ship::ConsoleVariable>(config);
    children.Add(cvars);

    // Same thread count as CreateDefaultInstance (one thread kept back for the game).
    size_t threadCount = std::max(1, (int32_t)std::thread::hardware_concurrency() - 2);
    auto threadPool = std::make_shared<Ship::ThreadPool>(threadCount);
    children.Add(threadPool);
    auto resourceManager = std::make_shared<Ship::ResourceManager>(threadPool);
    children.Add(resourceManager);

    // The window finds the control deck through the Context when it needs it.
    auto window = std::make_shared<Fast::Fast3dWindow>(config, cvars);
    auto controlDeck = std::make_shared<LUS::ControlDeck>(window, cvars);
    children.Add(controlDeck);
    children.Add(std::make_shared<Ship::CrashHandler>());
    auto console = std::make_shared<Ship::Console>();
    children.Add(console);
    children.Add(window);
    auto audio = std::make_shared<Ship::Audio>(Ship::AudioSettings{}, config);
    children.Add(audio);
    children.Add(std::make_shared<Ship::Events>());
    auto fileDrop = std::make_shared<Ship::FileDrop>(window);
    children.Add(fileDrop);

    // No asset archive yet (A3). The default main archive path is the app folder; with no
    // .o2r/.otr in it, libultraship opens the folder itself as an archive.
    nlohmann::json resourceArgs;
    resourceArgs["archivePaths"] = std::vector<std::string>{ Ship::Context::GetAppDirectoryPath() };
    resourceManager->Init(resourceArgs);

    console->Init();
    window->Init();
    fileDrop->Init();
    audio->Init();
    return context;
}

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

} // namespace

int main(int argc, char** argv) {
    // Command line: --rom <path> (the ROM to use), --check-data (check the game's data, no window).
    std::string romPath;
    bool checkData = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--rom" && i + 1 < argc) {
            romPath = argv[++i];
        } else if (a == "--check-data") {
            checkData = true;
        }
    }
    std::string exeDir = ExeDir(argv[0]);
    if (checkData) {
        return RunCheckData(romPath, exeDir);
    }

    // The game itself doesn't run yet (A4); load the ROM now so a missing or wrong one is reported early.
    std::string romError;
    if (!Rom::Load(romPath, exeDir, &romError)) {
        std::cerr << "Gwernia Reborn: " << romError << std::endl;
    } else {
        Port_FillData(&romError);   // the game's global tables, from the ROM
    }

    std::shared_ptr<Ship::Context> context;
    try {
        context = StartLibultraship();
    } catch (const std::exception& e) {
        std::cerr << "Gwernia Reborn: libultraship failed to start: " << e.what() << std::endl;
        return 1;
    }
    auto window = std::dynamic_pointer_cast<Fast::Fast3dWindow>(context->GetChildren().GetFirst<Ship::Window>());

    // An empty display list: each frame clears the screen and draws libultraship's menus only.
    static Gfx emptyFrame[] = { gsSPEndDisplayList() };
    while (window->IsRunning()) {
        window->HandleEvents();
        context->Tick();
        window->DrawAndRunGraphicsCommands(emptyFrame, {});
    }

    // Destroying the Context saves the window and config and shuts every component down.
    window.reset();
    context.reset();
    return 0;
}
