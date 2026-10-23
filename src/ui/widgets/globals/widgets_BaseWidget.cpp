// =============================================================================
// Global variables that used to be defined in widgets/BaseWidget.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// This file is not built yet.
// ROM: no code here; these variables live in the ROM's data block (.data/.bss).
// =============================================================================

#include "ui/widgets/BaseWidget.h"

FontStruct* font_pointer=NULL;

u16 HresMirror=0;

u16 VresMirror=0;

float fadeFloatMirror=1.0;

u32 widget_control_dat=0;

u8 widget_control_timer=30;

u32 widget_control_buttons;
