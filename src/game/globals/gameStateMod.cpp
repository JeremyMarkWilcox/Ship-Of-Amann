// =============================================================================
// Global variables that used to be defined in gameStateMod.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game. Globals: debug_switch_labels, boolean_labels, cheatStatus_labels, gamestatemod_byte, gGSMRomCopy, gamestatemod_pointer, gBufferedMenuP, gGSMWaitFrames, gGSMClassP.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   not used by our built code yet, so no address: debug_switch_labels, boolean_labels, cheatStatus_labels, gamestatemod_byte, gGSMRomCopy, gamestatemod_pointer, gBufferedMenuP, gGSMWaitFrames, gGSMClassP
// =============================================================================

#include "game/gameStateMod.h"

char** debug_switch_labels=NULL;

char**boolean_labels=NULL;

char**cheatStatus_labels=NULL;

u8 gamestatemod_byte=0;

void*gGSMRomCopy=NULL;

EventFlagPair* gamestatemod_pointer=NULL;

WBMGSM* gBufferedMenuP=NULL;

u8 gGSMWaitFrames=0;

GSMClass* gGSMClassP=NULL;
