// =============================================================================
// Global variables that used to be defined in sundial.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: user interface. Globals: gSundail.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gSundail at 0x800DB1B0 (ROM 0xDBDB0)
// =============================================================================

#include "ui/sundial.h"

struct sundail_struct * gSundail;
