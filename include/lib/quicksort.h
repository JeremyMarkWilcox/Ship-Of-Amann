// Quicksort for arrays.
// Code: src/lib/Quicksort.cpp

#pragma once

#include "engine/randClass.h"
#include "lib/stringN64.h"
#include "engine/heapN64.h"
extern Random gQuicksortSeed;
extern void* gQuicksortTempP;

//compares items, then returns 0,1, or -1.
typedef int   (*Sorter)(void *,void *);

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct Quicksort {
static int Move(void *ToSort,int low,int hi,int EntrySize,Sorter SortFunc);
static int Pick(void *ToSort,int low,int hi,int EntrySize,Sorter SortFunc);
static void Run(void** ToSort,int low,int hi,int EntrySize,Sorter SortFunc);
static void Sort(void** ToSort,u32 ArraySize,u32 EntrySize,Sorter SortFunc);
};

#define SWAP(A,B)\
      memcpy(gQuicksortTempP,A,EntrySize);\
      memcpy(A,B,EntrySize);\
      memcpy(B,gQuicksortTempP,EntrySize)

// no clue what this was for. pointer near end of .data
void passto_NOOP_800bdb34();

#define QSort(list,size,func) Quicksort::Sort((void**)&list,size,sizeof(list[0]),(Sorter)func)