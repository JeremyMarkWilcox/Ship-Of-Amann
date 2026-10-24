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
// PORT: (char*) casts: C++ won't put a string literal in a char* field; the game only reads these.
CauseString CauseStrings[] = {
    {CAUSE_BD, CAUSE_BD, (char*)"0"},
    {CAUSE_IP8, CAUSE_IP8, (char*)"1"},
    {CAUSE_IP7, CAUSE_IP7, (char*)"2"},
    {CAUSE_IP6, CAUSE_IP6, (char*)"3"},
    {CAUSE_IP5, CAUSE_IP5, (char*)"4"},
    {CAUSE_IP4, CAUSE_IP4, (char*)"5"},
    {CAUSE_IP3, CAUSE_IP3, (char*)"6"},
    {CAUSE_SW2, CAUSE_SW2, (char*)"7"},
    {CAUSE_SW1, CAUSE_SW1, (char*)"8"},
    {CAUSE_EXCMASK, EXC_INT, (char*)"9"},
    {CAUSE_EXCMASK, EXC_MOD, (char*)"10-TLB-MOD"},
    {CAUSE_EXCMASK, EXC_RMISS, (char*)"11-TLB-FETCH"},
    {CAUSE_EXCMASK, EXC_WMISS, (char*)"12"},
    {CAUSE_EXCMASK, EXC_RADE, (char*)"13"},
    {CAUSE_EXCMASK, EXC_WADE, (char*)"14"},
    {CAUSE_EXCMASK, EXC_IBE, (char*)"15"},
    {CAUSE_EXCMASK, EXC_DBE, (char*)"16"},
    {CAUSE_EXCMASK, EXC_SYSCALL, (char*)"17"},
    {CAUSE_EXCMASK, EXC_BREAK, (char*)"18"},
    {CAUSE_EXCMASK, EXC_II, (char*)"19"},
    {CAUSE_EXCMASK, EXC_CPU, (char*)"20"},
    {CAUSE_EXCMASK, EXC_OV, (char*)"21"},
    {CAUSE_EXCMASK, EXC_TRAP, (char*)"22"},
    {CAUSE_EXCMASK, EXC_VCEI, (char*)"23"},
    {CAUSE_EXCMASK, EXC_FPE, (char*)"24-FP"},
    {CAUSE_EXCMASK, EXC_WATCH, (char*)"25"},
    {CAUSE_EXCMASK, EXC_VCED, (char*)"26"},
    {0, 0, (char*)"Unknown"},
};
