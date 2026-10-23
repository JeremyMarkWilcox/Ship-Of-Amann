// =============================================================================
// Global variables that used to be defined in crafting/healer.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: user interface. Globals: gHealerWidget.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gHealerWidget at 0x800D79C0 (ROM 0xD85C0)
// =============================================================================

#include "ui/menus/crafting/healer.h"

WidgetMenuHealer* gHealerWidget=NULL;
