// =============================================================================
// Global variables that used to be defined in SceneData.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: Borg assets. Globals: gAnimationLookatVec.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gAnimationLookatVec at 0x800E4A40 (ROM 0xE5640)
// =============================================================================

#include "borg/SceneData.h"

vec3f gAnimationLookatVec={1,0,0};
