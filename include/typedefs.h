// Basic types (u8, s16, f32, Color32...) and small helpers used everywhere (STACK_PAD, IN_REG, COMPILER_BARRIER).

#pragma once

#include "../ultra/include/2.0I/ultra64.h"
// The game's OSScTask has startTime/totalTime (0x68 bytes, seen in Graphics::CreateTask and
// getTaskTime), which sched.h leaves out when _FINALROM is defined.
#ifdef _FINALROM
#undef _FINALROM
#include "../ultra/include/2.0I/PR/sched.h"
#define _FINALROM
#else
#include "../ultra/include/2.0I/PR/sched.h"
#endif


#include "versions.h"

extern s32 osAfterPreNMI(void); //not in libreultra

// The game's compiler gives every local array or struct a stack slot whose size is a
// multiple of 64 bytes (seen in the ROM's stack frames); GCC 2.95 only rounds to 8.
// Put STACK_PAD(name); right after such a local to reserve the same space:
//     u16 table[7] = {...};
//     STACK_PAD(table);
// (An uninitialized buffer can instead be a union with u8 space[64], see ROMCOPY_BUFFER.)
#define STACK_PAD(var)     u8 var##_pad[((sizeof(var) + 63) / 64) * 64 - ((sizeof(var) + 7) / 8) * 8]

// LAST RESORT ONLY (see CLAUDE.md "MATCHING TIPS"): for a function that matches in every
// way except the compiler's register or ordering choice, after other ways of writing it
// and the permuter have failed. Give every use a one-line comment saying why.
//   IN_REG: keep a local in one register, as the ROM does:
//       register u32 fixed IN_REG("$3");   // the ROM keeps each fixed-up pointer in $v1
//   COMPILER_BARRIER: stop the compiler from moving memory reads/writes across this point.
#define IN_REG(reg)          asm(reg)
#define COMPILER_BARRIER()   __asm__ volatile("" : : : "memory")

typedef long long    longlong;
typedef unsigned int    uint;

#ifndef uintptr_t
typedef unsigned long uintptr_t;
#endif

// One colour: red, green, blue, alpha (one byte each). A plain struct of bytes:
// the ROM copies it with lwl/lwr (byte alignment, see getHPColor), and GCC 2.95
// can't use the anonymous struct the old union had. (The old union also had
// u32 W, the same 4 bytes as one word.)
struct Color32 {
    u8 R, G, B, A;
};

#define ASCIIRange 94 //('~'-' ')

//common colors used by Color32

#define COLOR_WHITE 0xff,0xff,0xff,0xff
#define COLOR_OFFWHITE 0xe1,0xe1,0xe1,0xff
#define COLOR_OFFWHITE2 0xe1,0xe1,0xe1,200
#define COLOR_DARKGRAY 0x32,0x32,0x32,0xff
#define COLOR_DARKGRAY_T 0x32,0x32,0x32,0x96
#define COLOR_RED1 0x82,0x50,0x50,0xff
#define COLOR_TAN 200,180,100,0xff
#define COLOR_YELLOW_T 200,200,0,0xe1
#define COLOR_GREEN0 0,0xff,0,0xff
#define COLOR_GREENDARK 0x36,0x40,0,0xff
#define COLOR_BROWN1 0x67,0x46,0x3c,0xff
#define COLOR_BROWN2 0x44,0x2a,0x22,0xff
#define COLOR_PURPLE1 0x97,0x8d,0xbf,0xff
#define COLOR_BLACK 0,0,0,0xff
#define COLOR_BLACK2 0x1e,0x1a,0,0xff

#define IABS(x) if(x<0) x=-x

#define ARRAY_COUNT(arr) (s32)(sizeof(arr) / sizeof(arr[0]))
//memcpy Mtx(F)
#define MTXCPY(dst,src) *(Mtx*)dst=*(Mtx*)src

#define FLOOR(x,lo) if(x<lo) x=lo
#define CIEL(x,hi) if(x>hi) x=hi
#define CLAMP(x,lo,hi) FLOOR(x,lo); CIEL(x,hi)
//clamp a value to 0-1
#define CLAMP01(x) CLAMP(x,0.0,1.0)
//clamp a vec3's values to 0-1
#define CLAMP01V3(v) CLAMP01(v.x); CLAMP01(v.y); CLAMP01(v.z)
//turn a Vec3f or vec4f(v) into 32-bit RGB values for Color32*(c).
#define V3ToRGB(c,v) c->R=v.x*255; c->G=v.y*255; c->B=v.z*255

// OS_CYCLES_TO_USEC: libultra's own (cycles * 64 / 3000, a 64-bit division: the ROM's
// Graphics::getTaskTime shifts the time LEFT by 6 and keeps the low word of the result).
#define TIME_USEC OS_CYCLES_TO_USEC(osGetTime()) //clock time in microseconds

#undef OS_CYCLES_TO_NSEC
// dirty workaround to use "udivdi3" func instead
// should be the same formula, just simplified.
#define OS_CYCLES_TO_NSEC(c) udivdi3(c>>6,3)
#define TIME_NSEC OS_CYCLES_TO_NSEC(osGetTime()) //clock time in nanoseconds

