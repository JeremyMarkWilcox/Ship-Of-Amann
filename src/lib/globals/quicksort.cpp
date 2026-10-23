// =============================================================================
// Global variables that used to be defined in quicksort.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: libraries. Globals: gQuicksortSeed, gQuicksortTempP.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gQuicksortSeed at 0x800E6BA0 (zeroed memory, no bytes in the ROM)
//   gQuicksortTempP at 0x800E6BA4 (zeroed memory, no bytes in the ROM)
// =============================================================================

#include "lib/quicksort.h"

Random gQuicksortSeed;

void* gQuicksortTempP;
