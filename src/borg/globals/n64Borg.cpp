// =============================================================================
// Global variables that used to be defined in n64Borg.h
//
// Headers now only declare them (extern). These definitions wait here until
// the source file they really belong to is written; then move them there.
// System: Borg assets. Globals: borgFlag, borg_funcs_a, borg_funcs_b, gBorgHeaderSizes, AnimCache, borg_mem, borg_count, gBorgpointers, gBorgBytes, BorgListingPointer, borgFilesPointer, borgTotal.
// Not compiled until its real file is written.
// ROM (Rev 1; rom = address - 0x80000400 + 0x1000; read from the ROM's own instructions):
//   borgFlag at 0x800E4890 (ROM 0xE5490)
//   AnimCache at 0x800E4948 (ROM 0xE5548)
//   borg_mem at 0x800E494C (ROM 0xE554C)
//   borg_count at 0x800E4988 (ROM 0xE5588)
//   gBorgpointers at 0x800E49C4 (ROM 0xE55C4)
//   gBorgBytes at 0x800E49C8 (ROM 0xE55C8)
//   BorgListingPointer at 0x800E49CC (ROM 0xE55CC)
//   borgFilesPointer at 0x800E49D0 (ROM 0xE55D0)
//   borgTotal at 0x800E49D4 (ROM 0xE55D4)
//   gBorgHeaderSizes at 0x800E490C (ROM 0xE550C): N64 sizes 8,16,88,16,8,16,32,80,8,8,8,8,8,16,8. On PC it is
//   computed from the PC structs instead (they hold 8-byte pointers), not filled from the ROM.
//   not used by our built code yet, so no address: borg_funcs_a, borg_funcs_b
// =============================================================================

#include "borg/n64Borg.h"

u32 borgFlag=0;

BorgFuncA borg_funcs_a[]={
(BorgFuncA)borg0_func_a,(BorgFuncA)borg1_func_a,(BorgFuncA)borg2_func_a,
(BorgFuncA)borg3_func_a,(BorgFuncA)borg4_func_a,(BorgFuncA)borg5_func_a,
(BorgFuncA)borg6_func_a,(BorgFuncA)borg7_func_a,(BorgFuncA)borg8_func_a,
(BorgFuncA)borg9_func_a,(BorgFuncA)borg10_func_a,(BorgFuncA)borg11_func_a,
(BorgFuncA)borg12_func_a,(BorgFuncA)borg13_func_a,(BorgFuncA)borg14_func_a
};

BorgFuncB borg_funcs_b[]={
(BorgFuncB)borg0_func_b,(BorgFuncB)InitBorgTexture,(BorgFuncB)borg2_func_b,
(BorgFuncB)borg3_func_b,(BorgFuncB)borg4_func_b,(BorgFuncB)InitBorgScene,
(BorgFuncB)borg6_func_b,(BorgFuncB)borg7_func_b,(BorgFuncB)borg8_func_b,
(BorgFuncB)borg9_func_b,(BorgFuncB)borg10_func_b,(BorgFuncB)borg11_func_b,
(BorgFuncB)borg12_func_b,(BorgFuncB)borg13_func_b,(BorgFuncB)borg14_func_b
};

s32 gBorgHeaderSizes[15]= {
    sizeof(borgHeader),BorgHSize(1),BorgHSize(2),BorgHSize2(3),
    sizeof(borgHeader),BorgHSize2(5),BorgHSize(6),BorgHSize2(7),
    BorgHSize2(8),BorgHSize2(9),sizeof(borgHeader),BorgHSize(11),   // PORT: 8 was BorgHSize (header minus a pointer), but Borg8Header holds its data: the ROM's table says 8
    BorgHSize(12),BorgHSize(13),sizeof(borgHeader)};

u8 AnimCache=3;

unsigned int borg_mem[15]={0}; // int-sized (see n64Borg.h)

u32 borg_count[15]={0};

borgHeader** gBorgpointers=NULL;

s8* gBorgBytes=0; // PORT: signed, as declared in n64Borg.h (the ROM reads it with lb)

void* BorgListingPointer=0;

void* borgFilesPointer=0;

u32 borgTotal=0;
