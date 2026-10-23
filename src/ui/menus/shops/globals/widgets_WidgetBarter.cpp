// =============================================================================
// Global variables that used to be defined in widgets/WidgetBarter.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gBarterFloat at 0x800DEAA0 (ROM 0xDF6A0)
// =============================================================================

#include "ui/widgets/WidgetBarter.h"

float gBarterFloat=0;
