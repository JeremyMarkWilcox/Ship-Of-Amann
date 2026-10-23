// =============================================================================
// Global variables that used to be defined in widgets/WidgetTrainShop.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM (.data, Rev 1; rom = address - 0x80000400 + 0x1000):
//   gPartyPicker at 0x800DEA30 (ROM 0xDF630)
//   UINT_800ed580 at 0x800DEA60 (ROM 0xDF660)
// =============================================================================

#include "ui/widgets/WidgetTrainShop.h"

u32 UINT_800ed580=false;

u8 gPartyPicker=0;
