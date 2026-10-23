// =============================================================================
// Global variables that used to be defined in widgets/WidgetCombatTextbox.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: user interface. Globals: gWidgetCombatTextboxP, gCombatTextboxSpeaker.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gWidgetCombatTextboxP at 0x800E31A0 (ROM 0xE3DA0)
//   gCombatTextboxSpeaker at 0x800E31A4 (ROM 0xE3DA4)
// =============================================================================

#include "ui/widgets/WidgetCombatTextbox.h"

WidgetCombatTextbox* gWidgetCombatTextboxP=NULL;

ItemID gCombatTextboxSpeaker=0;
