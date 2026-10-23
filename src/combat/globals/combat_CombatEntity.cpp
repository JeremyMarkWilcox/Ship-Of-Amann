// =============================================================================
// Global variables that used to be defined in combat/CombatEntity.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: gAIScoreList.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gAIScoreList at 0x800E0C20 (ROM 0xE1820)
// =============================================================================

#include "combat/CombatEntity.h"

AIScoreList gAIScoreList = {0, 0, NULL}; // was aiscores_move, combat_AiScore_tally, combat_AiScores_pointer

u32 u32_800f5440; //used as 3rd arg for getSpellSafe(). not set, unused in said function.
