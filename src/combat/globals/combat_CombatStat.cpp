// =============================================================================
// Global variables that used to be defined in combat/CombatStat.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: combatStatIndicatorDat.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   combatStatIndicatorDat at 0x800E3200 (ROM 0xE3E00)
// =============================================================================

#include "combat/CombatStat.h"

CombatStatIndicatorHandler combatStatIndicatorDat;
