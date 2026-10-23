// =============================================================================
// Global variables that used to be defined in combat/SpellMarker.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: gCombatSpellMarker, CombatCurrentEnt_Y.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gCombatSpellMarker at 0x800E3240 (ROM 0xE3E40)
//   CombatCurrentEnt_Y at 0x800E3244 (ROM 0xE3E44)
// =============================================================================

#include "combat/SpellMarker.h"

SceneData* gCombatSpellMarker=NULL;

float CombatCurrentEnt_Y=0.0;
