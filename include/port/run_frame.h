// PORT (the test audit's item 6, 2026-11-24): one frame of the game, run the same way by the program's main loop
// (port/main.cpp) and the Linux check (tools/port/linux_check/main.cpp), so a script sees the same retraces in both.
// They were two loops and drifted: the program once stepped a turbo frame's script with the state the frame began in
// (the fast story run's M02 stopped on Windows only), while the Linux check stepped one retrace at a time.
//
// A frame is Port_FrameRetraces() retraces (the test tools' turbo, or the conversation skip's 8; else 1), counted after
// the frame's first step (a script's `turbo` line counts in its own frame); only the last one is drawn. Before each
// retrace a running script or lead-in (port/script.h) runs the commands that are due, with the state the retrace before
// it left: the first, with the state the last frame ended in.
#pragma once

#include <functional>
#include "port/boot.h"
#include "port/sched.h"

struct PortFrameHooks {
    // Before retrace i (0 to n - 1) of the frame's n, after the script's step for it. The program: the draw skipped
    // but for the last (port/gfx_draw.h), and at 0 a script's `render` height.
    std::function<void(int i, int n)> beforeRetrace;
    // After each retrace. The program: the retrace's draw ended; the Linux check: its log of the states.
    std::function<void(u32 retrace)> afterRetrace;
};

// The frame: its retraces, then the watchdog's beat (port/watchdog.h). *status: the state the frame begins in; after
// it, the state it ended in. False when the script ended in this frame: the frame still ran to its end (the last
// commands may want its picture: a screenshot). A lead-in's end isn't one (the player plays on: script.h).
bool Port_RunFrame(OSSched* sched, Port_GameStatus* status, const PortFrameHooks& hooks);
// The retraces a frame runs now: the test tools' turbo, or the conversation skip's (port/dialog_skip.h) when more.
int Port_FrameRetraces();
