// Linux test program (Claude's g++ check on the Linux side; not part of the Windows build), without libultraship.
//   check <exeDir> [rom]               the same RunCheckData as `ship-of-amann --check-data`
//   check --check-everything <exeDir> [<list>]  (M18) as ship-of-amann --check-everything [quick] (logs/check-everything.txt)
//   check --boot <frames> <exeDir>     boot the game as main.cpp does and run <frames> retraces (no window: each
//                                      frame's display list is walked, port/gfx_walk.h, then dropped)
//   check --script <file> <exeDir>     a scripted run (port/script.h), walking the display lists the same way
//   check --play-here <frames> <exeDir> <region> <cellX> <cellY> [<x> <z> [<y>]]   the editor's "Play here" lead-in (as
//                                      ship-of-amann --play-here), then <frames> retraces; logs where the player is
// See build.sh.

#include <csignal>
#include <cstdio>
#include <execinfo.h>
#include <unistd.h>
#include <cstdlib>
#include <string>
#include "check_data.h"
#include "port/watchdog.h"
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
#include "port/story.h"   // (M16)
#include "port/check_all.h"   // (M18)
#include "port/record_steps.h"   // (M20)
#include <filesystem>
#include <fstream>
#include <sys/wait.h>

// A crash prints where it happened (linked with -rdynamic, so the frames have function names; c++filt reads them).
static void OnCrash(int sig) {
    void* frames[64];
    int n = backtrace(frames, 64);
    fprintf(stderr, "\n[amann] signal %d, backtrace:\n", sig);
    backtrace_symbols_fd(frames, n, 2);
    _exit(128 + sig);
}

static std::string gPlayHere;   // --play-here: the warp's arguments (E5)

static int Boot(int frames, const std::string& exeDir, const char* script) {
    Port_OpenLog((exeDir + "/logs/ship-of-amann-port.txt").c_str());
    Port_ReportSetPaths(exeDir, exeDir + "/logs/ship-of-amann-port.txt", "", "", "linux-check");   // (stage J)
    Port_ToolsSetSaveFolder((exeDir + "/saves/library").c_str());   // (stage T5)
    Port_StorySetDir(exeDir);   // (M16: logs/story-run.txt)
    Port_RecordStepsSetDir(exeDir);   // (M20: logs/recorded-step.txt)
    Port_AudioDumpSetFolder(exeDir + "/audio");   // (M18: as port/main.cpp; the working folder may be another)
    std::string error;
    if (!Rom::Load("", exeDir, &error) || Port_FillData(&error) < 0) {
        Port_Log("%s", error.c_str());
        return 1;
    }
    std::string why;
    if (!Port_ContPakOpen(Port_ContPakPath(exeDir, script != nullptr), &why)) Port_Log("Controller Pak: %s", why.c_str());
    if (!Port_ContPakOpenAuto(Port_ContPakAutoPath(exeDir, script != nullptr), &why)) Port_Log("Autosave Pak: %s", why.c_str());
    if (script && !Port_ScriptLoad(script, &why)) {
        Port_Log("%s", why.c_str());
        return 1;
    }
    if (!gPlayHere.empty()) {   // (E5) as port/main.cpp's --play-here
        std::vector<std::string> lines = Port_PlayHereLines(gPlayHere);
        if (!Port_ScriptLoadLeadIn(lines, ("play here: warp " + gPlayHere).c_str(), &why)) {
            Port_Log("%s", why.c_str());
            return 1;
        }
        Port_SetSkipSplash(true);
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
    Port_WatchdogStart(10);   // (P5, as port/main.cpp)
    for (int i = 0; i < frames; i++) {
        // a scripted run ends with its script; the retrace in which it ends still runs (as port/main.cpp)
        bool scriptEnded = script && !Port_ScriptStep(s, sched->retraceCount + 1);
        if (!script && Port_ScriptActive()) Port_ScriptStep(s, sched->retraceCount + 1);   // (a lead-in)
        Port_SchedRetrace(sched);
        Port_WatchdogBeat();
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
    Port_WatchdogStop();
    Port_Log("ran %u retraces", sched->retraceCount);
    if (!gPlayHere.empty())
        Port_Log("play here: lead-in %s, %d failure(s); app state %d, game state %d, walking %d, map %d cell (%d, %d) at (%.1f, %.1f) in the cell",
                 Port_ScriptActive() ? "STILL RUNNING" : "ended", Port_ScriptFailures(), s.appState, s.gameState, s.walking ? 1 : 0,
                 s.map, s.cellX, s.cellY, s.cellPosX, s.cellPosZ);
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
    if (argc > 6 && std::string(argv[1]) == "--play-here") {   // (E5)
        gPlayHere = std::string(argv[4]) + " " + argv[5] + " " + argv[6];
        if (argc > 8) gPlayHere += std::string(" ") + argv[7] + " " + argv[8];
        if (argc > 9) gPlayHere += std::string(" ") + argv[9];
        return Boot(atoi(argv[2]), argv[3], nullptr);
    }
    // --script <file> <exeDir>: a scripted run (port/script.h), at most an hour of retraces
    if (argc > 3 && std::string(argv[1]) == "--script") {
        int r = Boot(60 * 60 * 60, argv[3], argv[2]);
        if (r == 0 && (Port_ScriptActive() || Port_ScriptFailures())) r = 1;
        Port_Log("script %s", r ? "FAILED" : "passed");
        return r;
    }
    if (argc > 2 && std::string(argv[1]) == "--check-everything") {   // (M18) as ship-of-amann --check-everything
        std::error_code ec;
        std::string self = std::filesystem::read_symlink("/proc/self/exe", ec).string();
        std::string dir = std::filesystem::absolute(argv[2], ec).string();
        PortCheckAllHost host;
        host.run = [&](const std::string& kind, const std::string& what, int timeoutSeconds) {
            std::string story = dir + "/logs/story-run-script.txt";
            if (kind == "story") std::ofstream(story) << "skip-splash\nstory-run\n";
            std::string cmd = "timeout " + std::to_string(timeoutSeconds) + " '" + self + "' ";
            cmd += kind == "data" ? "'" + dir + "'" : "--script '" + (kind == "story" ? story : what) + "' '" + dir + "'";
            int r = std::system((cmd + " > /dev/null 2>&1").c_str());
            if (r == -1 || !WIFEXITED(r)) return -1;
            return WEXITSTATUS(r) == 124 ? -2 : WEXITSTATUS(r);
        };
        std::string why;
        int r = Port_CheckEverything(dir, host, &why, argc > 3 ? argv[3] : "everything");
        if (r == 2) fprintf(stderr, "%s\n", why.c_str());
        return r;
    }
    std::string exeDir = argc > 1 ? argv[1] : ".";
    std::string rom = argc > 2 ? argv[2] : "";
    return RunCheckData(rom, exeDir);
}
