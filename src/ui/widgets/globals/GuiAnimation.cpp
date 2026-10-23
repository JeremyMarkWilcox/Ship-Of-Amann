// =============================================================================
// Global variables that used to be defined in GuiAnimation.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: user interface. Globals: double_array_0, double_array_1, double_array_2.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   double_array_0 at 0x800E65D0 (ROM 0xE71D0)
//   double_array_1 at 0x800E6600 (ROM 0xE7200)
//   not used by our built code yet, so no address: double_array_2
// =============================================================================

#include "ui/GuiAnimation.h"

GuiAnimatorStruct double_array_0={0.5,1.0,PiOver2,0.5,0.0,(PiOver2*2)};

GuiAnimatorStruct double_array_1={1.0,1.0,0.0,0.0,0.0,PiOver2};

GuiAnimatorStruct double_array_2={1.0,1.0,PiOver2,1.0,0.0,(PiOver2*3)};
