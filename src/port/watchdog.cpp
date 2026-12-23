// PORT (J4, P5): the freeze watchdog. See include/port/watchdog.h.
#include "port/watchdog.h"
#include "port/port_log.h"
#include "port/report.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#else
#include <csignal>
#include <execinfo.h>
#include <fstream>
#include <pthread.h>
#endif

bool Port_ScriptActive();   // (port/script.h's: declared alone, keeping libultra's headers away from windows.h)

namespace {
std::atomic<unsigned long long> sBeats{0};
std::atomic<int> sSeconds{10};
std::atomic<bool> sRun{false};
std::atomic<int> sFreezes{0};
std::thread sThread;

#ifdef _WIN32
HANDLE sMain = nullptr;

bool DebuggerAttached() { return IsDebuggerPresent() != FALSE; }

// The window's title bar held with the mouse, its edge dragged or its menu open: Windows keeps the main thread until the
// player lets go. No freeze.
bool HeldByWindows() {
    GUITHREADINFO info;
    memset(&info, 0, sizeof info);
    info.cbSize = sizeof info;
    return sMain && GetGUIThreadInfo(GetThreadId(sMain), &info) &&
           (info.flags & (GUI_INMOVESIZE | GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) != 0;
}

// The main thread's stack: paused only to copy its registers (paused while it holds the heap's lock, anything that
// allocates here would wait for ever), then walked from the copy while it runs on (a stuck loop stays where it is).
std::string MainStack() {
    if (!sMain) return "(no main thread handle)";
    CONTEXT ctx;
    memset(&ctx, 0, sizeof ctx);
    ctx.ContextFlags = CONTEXT_FULL;
    if (SuspendThread(sMain) == (DWORD)-1) return "(the main thread couldn't be paused)";
    BOOL got = GetThreadContext(sMain, &ctx);
    ResumeThread(sMain);
    if (!got) return "(the main thread's registers couldn't be read)";
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(process, nullptr, TRUE);   // (libultraship's crash handler may have done it already: harmless)
    STACKFRAME64 frame;
    memset(&frame, 0, sizeof frame);
    frame.AddrPC.Offset = ctx.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = ctx.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = ctx.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;
    std::string out;
    char line[512];
    for (int i = 0; i < 48; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, sMain, &frame, &ctx, nullptr, SymFunctionTableAccess64,
                         SymGetModuleBase64, nullptr) || frame.AddrPC.Offset == 0)
            break;
        char symBuf[sizeof(SYMBOL_INFO) + 256];
        SYMBOL_INFO* sym = (SYMBOL_INFO*)symBuf;
        memset(symBuf, 0, sizeof symBuf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 disp = 0;
        const char* name = SymFromAddr(process, frame.AddrPC.Offset, &disp, sym) ? sym->Name : "?";
        IMAGEHLP_LINE64 src;
        memset(&src, 0, sizeof src);
        src.SizeOfStruct = sizeof src;
        DWORD lineDisp = 0;
        if (SymGetLineFromAddr64(process, frame.AddrPC.Offset, &lineDisp, &src))
            snprintf(line, sizeof line, "%2d %s (%s:%lu)\n", i, name, src.FileName, (unsigned long)src.LineNumber);
        else
            snprintf(line, sizeof line, "%2d %s (0x%llx)\n", i, name, (unsigned long long)frame.AddrPC.Offset);
        out += line;
    }
    return out.empty() ? "(no frames)" : out;
}

void Tell(const std::string& folder, int seconds) {
    if (Port_ScriptActive()) return;   // (a scripted run: the log is enough)
    std::string text = "Ship Of Amann has not answered for " + std::to_string(seconds) +
                       " seconds.\n\nA report was written to\n" + folder +
                       "\n\nYou can close the game, or wait: if it comes back it carries on.";
    ClipCursor(nullptr);   // (a battle keeps the pointer inside the window)
    // (topmost: a full-screen window hid the crash's box, port/main.cpp; this one can't be minimised, it doesn't answer)
    MessageBoxA(nullptr, text.c_str(), "Ship Of Amann", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND | MB_TOPMOST);
}
#else
pthread_t sMain;
void* sFrames[64];
std::atomic<int> sDepth{-1};

void OnStackSignal(int) {
    sDepth = backtrace(sFrames, 64);   // (in the main thread, where it stopped)
}

bool DebuggerAttached() {
    std::ifstream status("/proc/self/status");
    std::string key;
    while (status >> key) {
        if (key == "TracerPid:") {
            int pid = 0;
            status >> pid;
            return pid != 0;
        }
    }
    return false;
}
bool HeldByWindows() { return false; }

std::string MainStack() {
    sDepth = -1;
    pthread_kill(sMain, SIGUSR2);
    for (int i = 0; i < 100 && sDepth < 0; i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    int depth = sDepth;
    if (depth <= 0) return "(the main thread didn't answer the stack signal)";
    char** names = backtrace_symbols(sFrames, depth);
    std::string out;
    for (int i = 0; i < depth; i++) {
        out += std::to_string(i) + " " + (names ? names[i] : "?") + "\n";
    }
    free(names);
    return out;
}

void Tell(const std::string& folder, int seconds) {
    if (Port_ScriptActive()) return;
    fprintf(stderr, "Ship Of Amann has not answered for %d seconds; a report: %s\n", seconds, folder.c_str());
}
#endif

void Watch() {
    using Clock = std::chrono::steady_clock;
    unsigned long long last = sBeats;
    Clock::time_point since = Clock::now();
    bool reported = false;
    while (sRun) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        unsigned long long now = sBeats;
        if (now != last) {
            if (reported) {
                double gone = std::chrono::duration<double>(Clock::now() - since).count();
                Port_Log("freeze: the game answers again (recovered after %.1f s)", gone);
                reported = false;
            }
            last = now;
            since = Clock::now();
            continue;
        }
        int limit = sSeconds;
        double quiet = std::chrono::duration<double>(Clock::now() - since).count();
        if (reported || quiet < limit) continue;
        if (DebuggerAttached() || HeldByWindows()) {   // (stopped at a breakpoint: not a freeze)
            since = Clock::now();
            continue;
        }
        std::string stack = MainStack();
        char what[256];
        snprintf(what, sizeof what, "a freeze: the game hasn't finished a frame for %d seconds (stuck while %s); the stack "
                 "below is the main thread's", limit, Port_Phase());
        Port_Log("FREEZE: no frame for %d s, while %s", limit, Port_Phase());
        std::string folder = Port_ReportWrite("freeze", what, stack.c_str());
        sFreezes++;
        reported = true;
        Tell(folder, limit);
    }
}
}   // namespace

void Port_WatchdogStart(int seconds) {
    if (sRun) return;
    if (seconds > 0) sSeconds = seconds;
#ifdef _WIN32
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &sMain,
                    THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
#else
    sMain = pthread_self();
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = OnStackSignal;
    sigaction(SIGUSR2, &sa, nullptr);
#endif
    sBeats = 0;
    sRun = true;
    sThread = std::thread(Watch);
    Port_Log("freeze watchdog: on (%d s)", (int)sSeconds);
}

void Port_WatchdogBeat() {
    sBeats++;
}

void Port_WatchdogStop() {
    if (!sRun) return;
    sRun = false;
    if (sThread.joinable()) sThread.join();
#ifdef _WIN32
    if (sMain) CloseHandle(sMain);
    sMain = nullptr;
#endif
}

void Port_WatchdogSetSeconds(int seconds) {
    if (seconds > 0) {
        sSeconds = seconds;
        Port_Log("freeze watchdog: %d s", seconds);
    }
}

int Port_WatchdogFreezes() {
    return sFreezes;
}

void Port_WatchdogTestFreeze(int seconds) {
    Port_Log("tools: freeze: the main thread busy for %d s (a test of the watchdog)", seconds);
    auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    volatile unsigned long long spin = 0;
    while (std::chrono::steady_clock::now() < until) spin++;
}

void Port_ProblemBox(const std::string& text) {   // (from Eternal Chaos's E9g)
    Port_Log("%s", text.c_str());
#ifdef _WIN32
    MessageBoxA(nullptr, text.c_str(), "Ship Of Amann", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
#endif
}
