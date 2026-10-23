// =============================================================================
// Global variables that used to be defined in game.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: game. Globals: orphanedByte, OrphanedFuncArg, newestJournal, some_ticker, some_toggle, gTrekUninitted, gLeavingTrek, gMemMakerFlag, gDelta, gTrekFadeInPending, gZoneMemoryFreed, gCinematicStartFrames.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   orphanedByte at 0x800DB090 (ROM 0xDBC90)
//   OrphanedFuncArg at 0x800DB098 (ROM 0xDBC98)
//   newestJournal at 0x800DB09C (ROM 0xDBC9C)
//   some_ticker at 0x800DB0A0 (ROM 0xDBCA0)
//   some_toggle at 0x800DB0A4 (ROM 0xDBCA4)
//   gTrekUninitted at 0x800DB0A6 (ROM 0xDBCA6)
//   gLeavingTrek at 0x800DB0A7 (ROM 0xDBCA7)
//   gMemMakerFlag at 0x800DB0A8 (ROM 0xDBCA8)
//   gDelta at 0x800DB0AA (ROM 0xDBCAA)
//   gTrekFadeInPending at 0x800DB0AC (ROM 0xDBCAC)
//   gZoneMemoryFreed at 0x800DB0B0 (ROM 0xDBCB0)
//   gCinematicStartFrames at 0x800DB0B4 (ROM 0xDBCB4)
// =============================================================================

#include "game/game.h"

u8 orphanedByte=0;

u32 OrphanedFuncArg=0;

s16 newestJournal=-1;

u32 gTrekFrames=0;

s16 gTrekStateAfterFade=0;

u8 gTrekUninitted=true;

u8 gLeavingTrek=0;

u8 gMemMakerFlag=false;

s16 gDelta=1;

u32 gTrekFadeInPending=1;

u32 gZoneMemoryFreed=0;

u16 gCinematicStartFrames=0;

void (*orphanedfuncPointer)(u32)=NULL;
