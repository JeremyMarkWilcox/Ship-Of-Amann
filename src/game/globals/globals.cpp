// =============================================================================
// Global variables that used to be defined in globals.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game. Globals: gGlobals, gPIManagerMessages, osSched_stack.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gGlobals at 0x800D80C8 (ROM 0xD8CC8)
//   not used by our built code yet, so no address: gPIManagerMessages, osSched_stack
// =============================================================================

#include "globals.h"

GlobalsAidyn gGlobals;

OSMesg* gPIManagerMessages=NULL;

void* osSched_stack=NULL;
