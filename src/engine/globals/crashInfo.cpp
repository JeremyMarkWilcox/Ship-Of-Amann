// =============================================================================
// Data of src/engine/crashInfo.cpp (the crash screen)
//
// This table lives in the game's .data (Rev 1: 0x800D7A20, ROM 0xD8620), and
// its strings in crashInfo's .rodata, just before the other crash texts. Our
// build (build_rom.sh) can't place a file's .data yet, so crashInfo.cpp only
// declares it. Move it back into crashInfo.cpp once .data can be placed.
// This file is not built yet.
// =============================================================================

#include "engine/crash.h"

// One line of the cause table: if (cause & mask) == value, the cause is "name".
struct CauseString {
    u32 mask;
    u32 value;
    char* name;
};

// The CPU cause register, explained. The retail game shows numbers; the debug
// build had words ("BD", "IP8", ..., "TLB modification exception", ...).
CauseString CauseStrings[] = {
    {CAUSE_BD, CAUSE_BD, "0"},
    {CAUSE_IP8, CAUSE_IP8, "1"},
    {CAUSE_IP7, CAUSE_IP7, "2"},
    {CAUSE_IP6, CAUSE_IP6, "3"},
    {CAUSE_IP5, CAUSE_IP5, "4"},
    {CAUSE_IP4, CAUSE_IP4, "5"},
    {CAUSE_IP3, CAUSE_IP3, "6"},
    {CAUSE_SW2, CAUSE_SW2, "7"},
    {CAUSE_SW1, CAUSE_SW1, "8"},
    {CAUSE_EXCMASK, EXC_INT, "9"},
    {CAUSE_EXCMASK, EXC_MOD, "10-TLB-MOD"},
    {CAUSE_EXCMASK, EXC_RMISS, "11-TLB-FETCH"},
    {CAUSE_EXCMASK, EXC_WMISS, "12"},
    {CAUSE_EXCMASK, EXC_RADE, "13"},
    {CAUSE_EXCMASK, EXC_WADE, "14"},
    {CAUSE_EXCMASK, EXC_IBE, "15"},
    {CAUSE_EXCMASK, EXC_DBE, "16"},
    {CAUSE_EXCMASK, EXC_SYSCALL, "17"},
    {CAUSE_EXCMASK, EXC_BREAK, "18"},
    {CAUSE_EXCMASK, EXC_II, "19"},
    {CAUSE_EXCMASK, EXC_CPU, "20"},
    {CAUSE_EXCMASK, EXC_OV, "21"},
    {CAUSE_EXCMASK, EXC_TRAP, "22"},
    {CAUSE_EXCMASK, EXC_VCEI, "23"},
    {CAUSE_EXCMASK, EXC_FPE, "24-FP"},
    {CAUSE_EXCMASK, EXC_WATCH, "25"},
    {CAUSE_EXCMASK, EXC_VCED, "26"},
    {0, 0, "Unknown"},
};
