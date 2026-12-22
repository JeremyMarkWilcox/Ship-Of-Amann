// Linux test program (Claude's g++ check on the Linux side; not part of the Windows build), without libultraship.
//   check <exeDir> [rom]               the same RunCheckData as `ship-of-amann --check-data`
//   check --check-everything <exeDir> [<list>]  (M18) as ship-of-amann --check-everything [quick] (logs/check-everything.txt)
//   check --boot <frames> <exeDir>     boot the game as main.cpp does and run <frames> retraces (no window: each
//                                      frame's display list is walked, port/gfx_walk.h, then dropped)
//   check --script <file> <exeDir>     a scripted run (port/script.h), walking the display lists the same way
//   check --play-here <frames> <exeDir> <region> <cellX> <cellY> [<x> <z> [<y>]]   the editor's "Play here" lead-in (as
//                                      ship-of-amann --play-here), then <frames> retraces; logs where the player is
//   check --story-point <frames> <exeDir> <step> [profile <name>] [--record-steps]   (the test audit's item 6) the
//   check --try <frames> <exeDir> <file>               program's other lead-ins, built as it builds them
//   check --load-save <frames> <exeDir> <name | path.sav>   (port/launch.h), then <frames> retraces; logs the same
// Every run goes frame by frame as the program's main loop does (port/run_frame.h: a frame is the turbo's retraces).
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
#include "port/rom_setup.h"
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
#include "port/launch.h"   // (the test audit's item 6: the switches' runs, as the program builds them)
#include "port/run_frame.h"   // (item 6: the program's frame of n retraces)
#include "port/save_picture.h"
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

static PortLaunch gLaunch;   // the run the switches start (port/launch.h: --script, --play-here and the other lead-ins)

static int Boot(int frames, const std::string& exeDir) {
    const bool script = !gLaunch.script.empty();
    Port_OpenLog((exeDir + "/logs/ship-of-amann-port.txt").c_str());
    Port_ReportSetPaths(exeDir, exeDir + "/logs/ship-of-amann-port.txt", "", "", "linux-check");   // (stage J)
    Port_ToolsSetSaveFolder((exeDir + "/saves/library").c_str());   // (stage T5)
    Port_StorySetDir(exeDir);   // (M16: logs/story-run.txt)
    Port_RecordStepsSetDir(exeDir);   // (M20: logs/recorded-step.txt)
    Port_AudioDumpSetFolder(exeDir + "/audio");   // (M18: as port/main.cpp; the working folder may be another)
    std::string error;
    if (!Port_RomFind("", exeDir, {}, nullptr, &error) || Port_FillData(&error) < 0) {
        Port_Log("%s", error.c_str());
        return 1;
    }
    std::string why;
    if (!gLaunch.loadSave.empty() && !std::filesystem::is_regular_file(Port_LaunchSaveFile(exeDir, gLaunch.loadSave))) {
        Port_Log("--load-save: there is no save %s", Port_LaunchSaveFile(exeDir, gLaunch.loadSave).c_str());   // (as the program)
        return 1;
    }
    // the throwaway paks for a script and every lead-in, the script or the lead-in loaded: as port/main.cpp (port/launch.h)
    if (!Port_ContPakOpen(Port_ContPakPath(exeDir, Port_LaunchThrowawayPaks(gLaunch)), &why)) Port_Log("Controller Pak: %s", why.c_str());
    if (!Port_ContPakOpenAuto(Port_ContPakAutoPath(exeDir, Port_LaunchThrowawayPaks(gLaunch)), &why)) Port_Log("Autosave Pak: %s", why.c_str());
    Port_SavePictureSetFolder((std::filesystem::path(exeDir) / "saves" / "pictures").string());   // U58 (as port/main.cpp)
    bool skipSplash = false;
    if (!Port_LaunchLoad(gLaunch, &skipSplash, &why)) {
        Port_Log("%s", why.c_str());
        return 1;
    }
    if (script) skipSplash = Port_ScriptSkipSplash();   // (K11g: in a script only when it asks)
    if (skipSplash) {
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
    // the frames as the program's main loop runs them (port/run_frame.h: the script stepped before each retrace, a frame
    // the turbo's retraces), each retrace's states logged; a scripted run ends with its script, after the frame it ended in
    PortFrameHooks hooks;
    hooks.afterRetrace = [&](u32 retrace) {
        Port_ReportTakePending();   // (stage J: a script's `report`; no screenshot here)
        Port_GameStatus t;
        Port_GetGameStatus(&t);
        if (t.appState != lastState) {
            Port_Log("retrace %u: app state %d -> %d", retrace, lastState, t.appState);
            lastState = t.appState;
        }
        if (t.appState == 1 && t.gameState != lastGame) {
            Port_Log("retrace %u: game state %d -> %d", retrace, lastGame, t.gameState);
            lastGame = t.gameState;
        }
        if (t.titleMenu != lastTitleMenu) {
            Port_Log("retrace %u: title menu %d -> %d", retrace, lastTitleMenu, t.titleMenu);
            lastTitleMenu = t.titleMenu;
        }
        if (retrace % 600 == 0) {
            Port_Log("retrace %u: app state %d, ticker %u, tasks %u, heap used %u KB", retrace, t.appState, t.ticker,
                     sched->taskCount, t.heapUsed / 1024);
            Port_Image2DReport();
        }
    };
    for (u32 ran = 0, first = sched->retraceCount; ran < (u32)frames; ran = sched->retraceCount - first)
        if (!Port_RunFrame(sched, &s, hooks)) break;
    Port_WatchdogStop();
    Port_Log("ran %u retraces", sched->retraceCount);
    std::vector<std::string> leadLines;
    std::string leadName;
    if (Port_LaunchLeadIn(gLaunch, &leadLines, &leadName, &why))   // (a lead-in: where it left the player)
        Port_Log("%s: lead-in %s, %d failure(s); app state %d, game state %d, walking %d, map %d cell (%d, %d) at (%.1f, %.1f) in the cell",
                 leadName.c_str(), Port_ScriptActive() ? "STILL RUNNING" : "ended", Port_ScriptFailures(), s.appState,
                 s.gameState, s.walking ? 1 : 0, s.map, s.cellX, s.cellY, s.cellPosX, s.cellPosZ);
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
    if (argc > 3 && std::string(argv[1]) == "--boot") return Boot(atoi(argv[2]), argv[3]);
    if (argc > 6 && std::string(argv[1]) == "--play-here") {   // (E5)
        gLaunch.playHere = std::string(argv[4]) + " " + argv[5] + " " + argv[6];
        if (argc > 8) gLaunch.playHere += std::string(" ") + argv[7] + " " + argv[8];
        if (argc > 9) gLaunch.playHere += std::string(" ") + argv[9];
        return Boot(atoi(argv[2]), argv[3]);
    }
    if (argc > 4 && std::string(argv[1]) == "--story-point") {   // (item 6) as ship-of-amann --story-point
        gLaunch.storyPoint = argv[4];
        for (int i = 5; i < argc; i++) {
            if (std::string(argv[i]) == "profile" && i + 1 < argc) gLaunch.storyPoint += std::string(" profile ") + argv[++i];
            else if (std::string(argv[i]) == "--record-steps") gLaunch.recordSteps = true;
        }
        return Boot(atoi(argv[2]), argv[3]);
    }
    if (argc > 4 && std::string(argv[1]) == "--try") {   // (item 6) as ship-of-amann --try
        gLaunch.tryPath = argv[4];
        return Boot(atoi(argv[2]), argv[3]);
    }
    if (argc > 4 && std::string(argv[1]) == "--load-save") {   // (item 6) as ship-of-amann --load-save
        gLaunch.loadSave = argv[4];
        return Boot(atoi(argv[2]), argv[3]);
    }
    // --script <file> <exeDir>: a scripted run (port/script.h), at most an hour of retraces
    if (argc > 3 && std::string(argv[1]) == "--script") {
        gLaunch.script = argv[2];
        int r = Boot(60 * 60 * 60, argv[3]);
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
            if (kind == "story") std::ofstream(story) << Port_LaunchStoryRunText("");   // (as the program's --story-run)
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
