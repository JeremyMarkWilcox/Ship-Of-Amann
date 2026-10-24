// =============================================================================
// Global variables that used to be defined in graphics.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: engine. Globals: res_mode_string, res_colormode.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   res_mode_string at 0x800D7EA0 (ROM 0xD8AA0)
//   res_colormode at 0x800D7EAC (ROM 0xD8AAC)
// =============================================================================

#include "engine/graphics.h"

// PORT: (char*) casts: the header declares char*, and C++ won't convert a string literal to it; never written.
char* res_mode_string[3]={(char*)"Normal Resolution",(char*)"High Resolution",(char*)"32 Bit Color"};

ResolutionSettings res_colormode[3]={
  {SCREEN_WIDTH,SCREEN_HEIGHT,0,16},
  {SCREEN_WIDTH_HI,SCREEN_HEIGHT,0,16},
  {SCREEN_WIDTH,SCREEN_HEIGHT,0,32}};
