// Linux test program (Claude's g++ check on the Linux side; not part of the Windows build), without libultraship.
//   check <exeDir> [rom]               the same RunCheckData as `ship-of-amann --check-data`
//   check --boot <frames> <exeDir>     boot the game as main.cpp does and run <frames> retraces (no window: each
//                                      frame's display list is walked, port/gfx_walk.h, then dropped)
//   check --script <file> <exeDir>     a scripted run (port/script.h), walking the display lists the same way
// See build.sh.

#include <csignal>
#include <cstdio>
#include <execinfo.h>
#include <unistd.h>
#include <cstdlib>
#include <string>
#include "check_data.h"
#include "port/audio_out.h"
#include "port/boot.h"
#include "port/data_image.h"
#include "port/port_log.h"
#include "port/report.h"
#include "port/tools.h"
#include "port/rom.h"
#include "port/contpak.h"
#include "port/save_order.h"
#include "port/script.h"
#include "port/gfx_walk.h"
#include "port/tex_cache.h"
#include "port/image2d.h"
#include "port/picture.h"
#include "port/sched.h"

// A crash prints where it happened (linked with -rdynamic, so the frames have function names; c++filt reads them).
static void OnCrash(int sig) {
    void* frames[64];
    int n = backtrace(frames, 64);
    fprintf(stderr, "\n[amann] signal %d, backtrace:\n", sig);
    backtrace_symbols_fd(frames, n, 2);
    _exit(128 + sig);
}

static int Boot(int frames, const std::string& exeDir, const char* script) {
    Port_OpenLog((exeDir + "/logs/ship-of-amann-port.txt").c_str());
    Port_ReportSetPaths(exeDir, exeDir + "/logs/ship-of-amann-port.txt", "", "", "linux-check");   // (stage J)
    Port_ToolsSetSaveFolder((exeDir + "/saves/library").c_str());   // (stage T5)
    std::string error;
    if (!Rom::Load("", exeDir, &error) || Port_FillData(&error) < 0) {
        Port_Log("%s", error.c_str());
        return 1;
    }
    std::string why;
    if (!Port_ContPakOpen(Port_ContPakPath(exeDir, script != nullptr), &why)) Port_Log("Controller Pak: %s", why.c_str());
    if (script && !Port_ScriptLoad(script, &why)) {
        Port_Log("%s", why.c_str());
        return 1;
    }
    if (script && Port_ScriptSkipSplash()) {   // K11g
        Port_SetSkipSplash(true);
        Port_Log("splash screens skipped");
    }
    if (const char* f = getenv("FILTER2D")) {   // FILTER2D=crisp|smooth|sharp: the 2D filter setting (stage F)
        Port_Image2DFilter filter;
        if (Port_Image2DParseFilter(f, &filter)) Port_Image2DSetSetting(filter);
        Port_Log("2D filter: %s", Port_Image2DFilterName(Port_Image2DGetSetting()));
    }
    if (getenv("WIDE")) {   // WIDE=1: the picture wide, as for a 16:9 window (stage H; the lists get the wide commands)
        Port_PictureSetSetting(PORT_PICTURE_WIDE);
        Port_PictureSetFrame(1920, 1080);
        Port_Log("picture: wide (16:9)");
    }
    Port_Log("boot: starting");
    bootproc();
    if (!Port_GameBooted()) {
        Port_Log("boot: the init thread didn't finish");
        return 1;
    }
    OSSched* sched = Port_GameScheduler();
    Port_GameStatus s;
    Port_GetGameStatus(&s);
    Port_Log("boot: done (app state %d, heap used %u KB)", s.appState, s.heapUsed / 1024);
    // nothing is drawn here: the lists are walked (A5 G1); no sound output: the fixed clock paces it (A6 S3)
    Port_SchedSetHandlers(sched, Port_GfxWalkTask, Port_AudioTask);
    int lastState = s.appState;
    int lastGame = -1;
    int lastTitleMenu = -1;
    for (int i = 0; i < frames; i++) {
        // a scripted run ends with its script; the retrace in which it ends still runs (as port/main.cpp)
        bool scriptEnded = script && !Port_ScriptStep(s, sched->retraceCount + 1);
        Port_SchedRetrace(sched);
        Port_ReportTakePending();   // (stage J: a script's `report`; no screenshot here)
        Port_GetGameStatus(&s);
        if (s.appState != lastState) {
            Port_Log("retrace %u: app state %d -> %d", sched->retraceCount, lastState, s.appState);
            lastState = s.appState;
        }
        if (s.appState == 1 && s.gameState != lastGame) {
            Port_Log("retrace %u: game state %d -> %d", sched->retraceCount, lastGame, s.gameState);
            lastGame = s.gameState;
        }
        if (s.titleMenu != lastTitleMenu) {
            Port_Log("retrace %u: title menu %d -> %d", sched->retraceCount, lastTitleMenu, s.titleMenu);
            lastTitleMenu = s.titleMenu;
        }
        if (sched->retraceCount % 600 == 0) {
            Port_Log("retrace %u: app state %d, ticker %u, tasks %u, heap used %u KB", sched->retraceCount,
                     s.appState, s.ticker, sched->taskCount, s.heapUsed / 1024);
            Port_Image2DReport();
        }
        if (scriptEnded) break;
    }
    Port_Log("ran %u retraces", sched->retraceCount);
    if (!script) {   // (a script reports these itself, at its end)
        Port_GfxWalkReport();
        Port_TexReport();
        Port_Image2DReport();
    }
    if (getenv("SAVETEST")) {   // SAVETEST=1: a save round trip at the end (port/save_order.h)
        std::string report;
        bool ok = Port_SaveRoundTrip(&report);
        Port_Log("save round trip %s: %s", ok ? "passed" : "FAILED", report.c_str());
    }
    return 0;
}

int main(int argc, char** argv) {
    signal(SIGSEGV, OnCrash);
    signal(SIGABRT, OnCrash);
    if (argc > 3 && std::string(argv[1]) == "--boot") return Boot(atoi(argv[2]), argv[3], nullptr);
    // --script <file> <exeDir>: a scripted run (port/script.h), at most an hour of retraces
    if (argc > 3 && std::string(argv[1]) == "--script") {
        int r = Boot(60 * 60 * 60, argv[3], argv[2]);
        if (r == 0 && (Port_ScriptActive() || Port_ScriptFailures())) r = 1;
        Port_Log("script %s", r ? "FAILED" : "passed");
        return r;
    }
    std::string exeDir = argc > 1 ? argv[1] : ".";
    std::string rom = argc > 2 ? argv[2] : "";
    return RunCheckData(rom, exeDir);
}
