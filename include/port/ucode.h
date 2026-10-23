// PORT: minimal PC-port stand-in for the N64 microcode symbols (libultraship has none).
// Written from how the game uses them (Graphics::CreateTask, the audio task): the start/end of
// each RSP microcode's code and data, which the game puts in its OSTask. On PC libultraship
// interprets display lists itself, so these are only declared here; T7 defines them as stubs, and
// the scheduler that would read them is replaced in stage A4 (graphics) and A6 (audio).

#pragma once

#include "libultraship/libultra/types.h"

// Sizes the game puts in the task (bytes): the RSP's code and data memory, and the F3DEX2
// matrix stack (8 levels of 64-byte matrices).
#define SP_UCODE_SIZE 4096
#define SP_UCODE_DATA_SIZE 2048
#define SP_DRAM_STACK_SIZE8 0x400

extern u8 rspbootTextStart[], rspbootTextEnd[];               // boot code (every task)
extern u8 gspF3DEX2_fifoTextStart[], gspF3DEX2_fifoDataStart[]; // graphics: F3DEX2, FIFO version
extern u8 aspMainTextStart[], aspMainDataStart[];             // audio
