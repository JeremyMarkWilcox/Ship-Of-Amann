// The crash screen and its thread.
// Code: src/engine/crashInfo.cpp, src/engine/CrashThread.cpp

#pragma once

#include "typedefs.h"

struct CrashSub{
    uintptr_t var0; // PORT: uintptr_t (was u32; it holds the thread argument, a pointer)
    char position[128];
    char Cause[128];
    u8 IsManualCrash;
};

struct CrashManager {
    u8 Stack[2120];
    OSThread Thread;
    OSMesg Mesgs;
    OSMesgQueue MesgQ;
    CrashSub sub;
    void (*Func)(CrashSub*);
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Crash {
    static void InitProc(void (*handle)(CrashSub*),void* arg1,u8 Pri,u16 ID);
    static void CrashProc(void* x);
    static void InitEventMesg(void);
    #if DEBUGVER
    static void ManualCrash(char *pos,char *cause);
    #else
    static void ManualCrash(void);
    #endif
};

//functions used for crashed state (add to Crash namespace later?)

typedef u16 CrashBuff[300][400]; //framebuffer used in "crash" mode
//address is +0x20 past .bss in retail, +0x30 past .bss in debug

void Crash_SetFrame(CrashBuff *screen, u16 color);
u16 crash_strlen(char *text);
void crash_text(CrashSub *crash, CrashBuff *screen);
void Ofunc_80006a4c(u16 *,u32 *);
u16 strlenX8(char *text);
void crash_print_2(CrashBuff *,char *,u32,u16,u16);
void FUN_80006c6c(void *,u8 *,u8 *,u8 *);
void crash_text_2(CrashSub *,CrashBuff*);
//extern Ofunc_8000729c(CrashBuff *,u16,u16,void *,void *,void *,void *,void *,void *,void *,void *);
void stack_dump(CrashSub *,CrashBuff *);
void crash_handler(CrashSub *crash);
void heap_error(CrashBuff*,char*,s32,int,int,int,int,s32,int);
void heap_walk(CrashSub *,CrashBuff *);
void crash_print(CrashBuff *screen, const char* text, u16 x, u16 y, u8 r, u8 g, u8 b);
extern u8 gCrashFont[][8];
extern u8 crash_framebuffer[]; //memory for the crash screen; crash_handler aligns it to 64 bytes

// PORT: on PC, CRASH stops at once and reports where and why. On the N64 it woke the crash thread, which
// halted the game and showed the crash screen (the retail build even dropped the two strings); on PC that
// thread doesn't run, so the game would carry on after a fatal error. Defined in src/port/crash.cpp.
void Port_GameCrash(const char* pos, const char* cause);
#define CRASH(pos, cause) Port_GameCrash(pos, cause);