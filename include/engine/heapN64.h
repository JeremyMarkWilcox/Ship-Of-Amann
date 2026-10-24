// The game's memory heap: allocate, free and check memory.
// Code: src/engine/Heap.cpp

#pragma once

#include <type_traits>
#include "typedefs.h"
#include "lib/stringN64.h"

struct MemMon_struct {
    void * memRegionStart;
    void * memRegionNext;
    void * memRegionMaxCurr;
    u32 memFreeMax;
    u32 memUsed;
    u32 memFree;
    u32 obj_count;
    u32 obj_count_2;
    u32 obj_free;
    u32 memFree_2;
    char text[256];
    u8 flag;
    u8 pad[7];
};

struct HeapBlock{
    u32 size;
    #if DEBUGVER
    char filename[24]; //ommited in retail version
    #endif
};

typedef void (*memPrint)(u16 * , char *, s32 , int, int, int, int, s32, int);
extern MemMon_struct gMemMonitor;

void HeapInit(void *start,size_t size);
// PORT: const char*: callers pass string literals (FILENAME or ""), which C++ makes const.
void * N64HeapAlloc(size_t size,const char *file,u32 line);
void N64HeapFree(void *X,const char *cpp,u32 line);
u32 GetAllocSize(void *X);
u32 Ofunc_get_MemFreeMax(void);
u32 get_memUsed(void);
u32 get_MemFree(void);
u32 Ofunc_get_objCount(void);
u32 Ofunc_get_obj_count_2(void);
u32 get_obj_free();
u32 get_memFree_2(void);
void print_mem_allocated(memPrint *func_, u16 *buff);
void malloc_update_mem_mon(HeapBlock *h, u32 blockSize);
// PORT: the game no longer replaces the global operator new/delete (see Heap.cpp); the standard ones are used.

//discern from debug keeping filename and line of script, and retail ommiting both
#if DEBUGVER
#define HALLOC(x,line) N64HeapAlloc(x,FILENAME,line)
#define HFREE(x,line) N64HeapFree(x,FILENAME,line)
#else
#define HALLOC(x,line) N64HeapAlloc(x,"",0)
// PORT: the PC source position (retail passed nothing), so a bad free names its caller (A4 M5)
#define HFREE(x,line) N64HeapFree(x,__FILE__,__LINE__)
#endif
// PORT: the type of x without a reference (decltype; was GCC's __typeof__, which MSVC lacks)
#define ALLOCS(x,s,line) x=(std::remove_reference_t<decltype(x)>)(HALLOC(s,line))
#define ALLOC(x,line) ALLOCS(x,sizeof(*x),line)
//lvalue alloc
#define ALLOCL(x,line) {void* p=HALLOC(sizeof(*x),line);\
                       x=(std::remove_reference_t<decltype(x)>)(p);}
#define FREE(x,line) HFREE(x,line); x=NULL
//lvalue free
#define FREEL(x,line) {void* p = x;HFREE(p,line); p=(NULL);}
#define FREEPTR(x,line) if(x!=NULL) {FREE(x,line);}