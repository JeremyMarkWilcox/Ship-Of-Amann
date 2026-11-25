// Basic types (u8, s16, f32, Color32...) and small helpers used everywhere (STACK_PAD, IN_REG, COMPILER_BARRIER).

#pragma once

// PORT: libultra (types, OS, GBI, gu...) comes from libultraship. The game's display lists are
// F3DEX2, so F3DEX_GBI_2 must be defined before gbi.h (CMakeLists.txt defines it for every target).
#ifndef F3DEX_GBI_2
#error "F3DEX_GBI_2 must be defined (the game's display lists are F3DEX2)"
#endif
#include "libultraship/libultra.h"
#include "port/gbi_extra.h" // PORT: gSPSegment, gSPDisplayList, gSPVertex (libultraship leaves them to the port)
// PORT: libultraship has no scheduler or audio library; these are the port's own stand-ins
// (the N64 SDK's ultra64.h used to bring both in). The game's OSScTask, with startTime/totalTime,
// is in port/sched.h.
#include "port/sched.h"
#include "port/libaudio.h"
#include "port/os_extra.h" // PORT: libultra calls libultraship doesn't declare


#include "versions.h"

extern s32 osAfterPreNMI(void); //not in libreultra

// PORT: STACK_PAD, IN_REG and COMPILER_BARRIER were matching aids for the N64 build (GCC 2.95
// had to give the ROM's exact bytes). They never changed what the code does, so on PC they
// expand to nothing; the uses stay so the decompiled code reads the same.
//   STACK_PAD(name); after a local array or struct reserved the rest of the 64-byte stack slot
//     the game's compiler gave it (GCC 2.95 only rounds to 8). Now an empty statement.
//   IN_REG("$n") kept a local in one MIPS register, as the ROM does:
//       u32 fixed IN_REG("$3");   // the ROM keeps each fixed-up pointer in $v1
//   COMPILER_BARRIER() stopped the compiler from moving memory reads/writes across that point.
#define STACK_PAD(var)
#define IN_REG(reg)
#define COMPILER_BARRIER()

typedef long long    longlong;
typedef unsigned int    uint;

// PORT: uintptr_t comes from <stdint.h> (via libultraship); the old fallback typedef was 32-bit.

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
// PORT (Q47): the parchment menus' highlight pulses from COLOR_BROWN2 to this darker purple (OPTIONS_ACCENT_DARK),
// not to the pale COLOR_PURPLE1, at which the chosen line read lighter than the rest, as if disabled
#define COLOR_PORT_SELECT 0x6e,0x3c,0xaa,0xff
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

