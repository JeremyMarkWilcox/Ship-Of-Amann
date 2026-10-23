// =============================================================================
// Global variables that used to be defined in combat/markers.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: CombatMarkerVec2, gCombatMarkers, mapmarker_borg9, sMarkerTempV3D.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   CombatMarkerVec2 at 0x800E3170 (ROM 0xE3D70)
//   gCombatMarkers at 0x800E3178 (ROM 0xE3D78)
//   mapmarker_borg9 at 0x800E317C (ROM 0xE3D7C)
//   sMarkerTempV3D at 0x800E6930 (zeroed memory, no bytes in the ROM)
// =============================================================================

#include "combat/markers.h"

vec2f CombatMarkerVec2={0,1.0};

CombatMarker* gCombatMarkers=NULL;

Borg9Data* mapmarker_borg9=NULL;

vec3f sMarkerTempV3A,sMarkerTempV3B,sMarkerTempV3C,sMarkerTempV3D;
