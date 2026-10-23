// =============================================================================
// Global variables that used to be defined in freeQueue.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: Borg assets. Globals: queueHeadFreeFlag.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   queueHeadFreeFlag at 0x800E65C0 (ROM 0xE71C0)
// =============================================================================

#include "borg/freeQueue.h"

u16 queueHeadFreeFlag=false;
