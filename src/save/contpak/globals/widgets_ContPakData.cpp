// =============================================================================
// Global variables that used to be defined in widgets/ContPakData.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: save files. Globals: contPakDat, gContPakDatTimer.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   contPakDat at 0x800E3120 (ROM 0xE3D20)
//   gContPakDatTimer at 0x800E3124 (ROM 0xE3D24)
// =============================================================================

#include "ui/widgets/ContPakData.h"

WidgetContPakData* contPakDat=NULL;

u16 gContPakDatTimer=0;
