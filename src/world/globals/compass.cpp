// =============================================================================
// Global variables that used to be defined in compass.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: Rev 1 RAM addresses, read from the ROM's own instructions (for a variable in .data
// the ROM offset is RAM - 0x7FFFF400; .bss variables have no bytes in the ROM):
//   gCompass: 0x800DB1A0
// =============================================================================

#include "world/compass.h"

Compass_s* gCompass;
