// N64Print, the on-screen text log (the debug build shows it; retail keeps a few parts).
// Code: src/debug/N64Print.cpp

#pragma once

#include "engine/mathN64.h"
#include "engine/Controller.h"

//struct for displayed debug messages 
struct N64PrintStruct {
    char *text;
    vec4f color; //0-1 RGBA
    s16 ShortA;
};

// The debug text functions. A struct of static functions, not a namespace:
// the SN compiler the game was built with has no namespaces.
struct N64Print {
    static void UnkA(s32 unused, u16 show);
    static void UnkB(void);
    static void Toggle(N64PrintStruct* print, controller_aidyn* cont);
    static void Clear(void);
    static void Init(N64PrintStruct* print);
    static void Free(void);
    static char* CleanText(char *text, char stop, s16 count);
    static void PrintCheck(char *x);
    #if DEBUGVER
    static void Print(char *text);
    #else
    static void Print();
    #endif
    static Gfx* Draw(Gfx*gfx,s16 delta);
};

//discern between debug and retail print funcs
#if DEBUGVER
#define N64PRINT(txt) N64Print::Print(txt)
#else
#define N64PRINT(txt) N64Print::Print()
#endif

// Defined once elsewhere; declared here so every file can use them.
extern N64PrintStruct* gN64PrintP;   // the debug text box (NULL in the retail game)
extern u16 show_debug_queue;         // 1 = show the debug text on screen
extern u16 ofunc_value;              // saved copy of show_debug_queue (see N64Print::UnkA)