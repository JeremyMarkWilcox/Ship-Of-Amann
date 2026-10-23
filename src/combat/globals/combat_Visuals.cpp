// =============================================================================
// Global variables that used to be defined in combat/Visuals.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: combat. Globals: gSpellCastFade, gSceneLoadDelay, SpellVisuals.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   gSpellCastFade at 0x800E3254 (ROM 0xE3E54)
//   gSceneLoadDelay at 0x800E3258 (ROM 0xE3E58)
//   SpellVisuals at 0x800E325C (ROM 0xE3E5C)
// =============================================================================

#include "combat/Visuals.h"

s32 gSpellCastFade=0;

u8 gSceneLoadDelay=5;

SpellVisuals_struct SpellVisuals={0};
