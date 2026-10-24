// =============================================================================
// Global variables that used to be defined in combat/CombatStruct.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: gCombatP, encounterType_labels, walking_labels, element_labels, A.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gCombatP at 0x800E0C30 (ROM 0xE1830)
//   encounterType_labels at 0x800E0C34 (ROM 0xE1834)
//   walking_labels at 0x800E0C38 (ROM 0xE1838)
//   element_labels at 0x800E0C40 (ROM 0xE1840)
//   not used by our built code yet, so no address: A
// =============================================================================

#include "combat/CombatStruct.h"

CombatStruct* gCombatP=NULL;

char** encounterType_labels=NULL;

char** walking_labels=NULL;

char** element_labels=NULL;

// PORT: removed three stray lines here (the tail of a macro body copied in by mistake: "else A = ...;
// B = (u8)A; if (!A) B = 1;"). They weren't a definition and never compiled.
