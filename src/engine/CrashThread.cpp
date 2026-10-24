// =============================================================================
// Engine: the crash thread
//
// A thread that sleeps until the CPU faults (or the game calls ManualCrash),
// then runs the crash handler (the crash screen) with the details.
// In the retail game ManualCrash only says "RELEASE VERSION / NO CRASH INFO";
// the debug build passed the place and the cause of the error.
//
// Used by: the boot code (InitProc), and every CRASH() in the game.
//
// ROM: 0x8EFB0-0x8F160 (Rev 1; splat name ManualCrash)
// =============================================================================
// BUILD: ManualCrash 8efb0   (yaml file name, ROM start: this file is finished and built into the ROM)

#include "engine/crash.h"
#include "lib/stringN64.h"
#include "port/threads.h"   // PORT: the crash thread as a step (A4 M1)

CrashManager gCrashManager;   // in the data block (not split yet)  // PORT: was extern (N64 data block). zero in the ROM too (0xE3EB0)

// Start the crash thread: <handle> is called with the crash details (and <arg>).
void Crash::InitProc(void (*handle)(CrashSub *), void *arg, u8 Pri, u16 ID) {
    CLEAR(&gCrashManager);
    gCrashManager.Func = handle;
    gCrashManager.sub.var0 = (uintptr_t)arg;   // PORT: uintptr_t (was a 32-bit cast of a pointer)
    // the stack grows down from the thread struct, which follows it
    osCreateThread(&gCrashManager.Thread, ID, CrashProc, NULL, &gCrashManager.Thread, Pri);
    osStartThread(&gCrashManager.Thread);
}

static bool CrashProc_Step();   // PORT: one pass of Crash::CrashProc's loop (include/port/threads.h)

// The crash thread: wait for a fault, then call the handler.
// PORT: on PC this is the part before the loop; the loop is CrashProc_Step (A4 M1). Nothing sends it a message
// on PC (no CPU faults reach the game, and nothing calls ManualCrash: CRASH goes to Port_GameCrash).
void Crash::CrashProc(void *arg) {
    InitEventMesg();
    Port_SetThreadStep(CrashProc_Step);
}

// PORT: one pass of Crash::CrashProc's loop: handle one message, or return false if there is none.
static bool CrashProc_Step() {
    OSMesg msg;
    if (osRecvMesg(&gCrashManager.MesgQ, &msg, OS_MESG_NOBLOCK) == -1) return false;   // waiting
    (*gCrashManager.Func)(&gCrashManager.sub);
    return true;
}

// Ask to be woken when the CPU faults.
void Crash::InitEventMesg() {
    osCreateMesgQueue(&gCrashManager.MesgQ, &gCrashManager.Mesgs, 1);
    osSetEventMesg(OS_EVENT_FAULT, &gCrashManager.MesgQ, MesgInt(1));   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
    gCrashManager.sub.IsManualCrash = false;
}

// Stop the game on purpose (an error the game found itself).
void Crash::ManualCrash() {
    const char *pos = "RELEASE VERSION";   // the debug build passed these in (PORT: const, literals)
    const char *cause = "NO CRASH INFO";
    gCrashManager.sub.IsManualCrash = true;
    STRCPYSafe(gCrashManager.sub.position, pos);
    STRCPYSafe(gCrashManager.sub.Cause, cause);
    osSendMesg(&gCrashManager.MesgQ, MesgInt(1), OS_MESG_NOBLOCK);   // PORT: OSMesg through .ptr (libultraship's OSMesg is a union)
}
