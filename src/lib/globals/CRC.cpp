// =============================================================================
// Global variables that used to be defined in CRC.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "lib/CRC.h"

u32* gCRCTableP;
