// PORT (the test audit's item 6): one frame of the game for the program and the Linux check (include/port/run_frame.h).

#include "port/run_frame.h"

#include "port/dialog_skip.h"
#include "port/port_log.h"
#include "port/script.h"
#include "port/tools.h"
#include "port/watchdog.h"

int Port_FrameRetraces() {
    int n = Port_ToolsTurbo();   // (T1: n retraces a frame, only the last one drawn)
    if (Port_DialogSkipRetraces() > n) n = Port_DialogSkipRetraces();   // (L9: skipping a conversation)
    return n < 1 ? 1 : n;
}

bool Port_RunFrame(OSSched* sched, Port_GameStatus* status, const PortFrameHooks& hooks) {
    // the script's input for the frame's first retrace (P5: a freeze report names the phase); the retrace in which it
    // ends still runs, and the rest of its frame
    Port_SetPhase("the script's step");
    bool ended = Port_ScriptActive() && !Port_ScriptStep(*status, sched->retraceCount + 1);
    const int n = Port_FrameRetraces();
    Port_SetPhase("the game's retrace");
    for (int i = 0; i < n; i++) {
        // each retrace after the first: the script sees the state the one before left (given the frame's first state,
        // a script missed a state shorter than the turbo: the 5 retraces on the map between M02's battle and Oriana's
        // talk, and the fast story run stopped there on Windows)
        if (i > 0 && Port_ScriptActive()) {
            Port_GetGameStatus(status);
            if (!Port_ScriptStep(*status, sched->retraceCount + 1)) ended = true;
        }
        if (hooks.beforeRetrace) hooks.beforeRetrace(i, n);
        Port_SchedRetrace(sched);
        if (hooks.afterRetrace) hooks.afterRetrace(sched->retraceCount);
    }
    Port_WatchdogBeat();   // (P5: a frame finished)
    Port_SetPhase("the main loop");
    Port_GetGameStatus(status);
    return !ended;
}
