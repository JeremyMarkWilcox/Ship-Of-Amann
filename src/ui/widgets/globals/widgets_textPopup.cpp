// =============================================================================
// Global variables that used to be defined in widgets/textPopup.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "ui/widgets/textPopup.h"

u8 textbox_alpha = 0xff;    // (one array in the old header; the ROM uses the two bytes as separate variables)
u8 textbox_bgAlpha = 0xff;
