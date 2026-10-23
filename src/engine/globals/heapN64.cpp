// =============================================================================
// Global variables that used to be defined in heapN64.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: engine. Globals: gMemMonitor.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gMemMonitor at 0x800E3DD0 (ROM 0xE49D0)
// =============================================================================

#include "engine/heapN64.h"

MemMon_struct gMemMonitor={0};
