// =============================================================================
// Global variables that used to be defined in memcheck.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: engine. Globals: gMemCheckStruct, gExpPakFlag.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gMemCheckStruct at 0x800D7E68 (ROM 0xD8A68)
//   gExpPakFlag at 0x800D7E94 (ROM 0xD8A94)
// =============================================================================

#include "engine/memcheck.h"

MemCheck_struct gMemCheckStruct={0};

u16 gExpPakFlag=0;
