// =============================================================================
// Global variables that used to be defined in widgets/PauseWidget.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "ui/widgets/PauseWidget.h"

u16 pause_menu_borg8[]={BORG8_PauseBGOptions,BORG8_PauseBGStats,BORG8_PauseBGMap};

float scroll_floats[]={27.0,0,-26.0,0};
