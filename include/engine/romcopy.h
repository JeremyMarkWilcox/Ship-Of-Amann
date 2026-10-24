// RomCopy: reading data from the cartridge ROM.
// Code: src/engine/RomCopy.cpp

#pragma once

#include "typedefs.h"
#include "engine/crash.h"
#include "lib/stringN64.h"

struct romcopy_struct{
    OSMesg msg;
    OSMesgQueue msgQ;
    void* VAddr;
    uintptr_t devAddr; // PORT: uintptr_t, like osPiStartDma's (was u32; it is set from a pointer)
    u32 bytes;
};

struct RomcopyManageStruct{
    void* stack;
    OSMesg* mesgPointer;
    romcopy_struct* dmaStructs;
    u8* dmaIndicies;
    OSThread Thread;
    OSMesgQueue mesgQ0x1c0;
    OSMesg mesg0x1d8;
    OSMesgQueue mesgQ0x1dc;
    u8 flag;
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct RomCopy {
  static void Init(u8 pri,u8 id); // u8 in the ROM (andi 0xFF)
  static void proc(void* arg);
  static void InitQueue(void);
  static u8 Copy(void *dest,void *source,u32 len,u32 type,const char* cpp,u32 line); // the symbol file's RomCopy::RomCopy (a struct can't have a function with its own name)
  static u8 Cancel(u8 index,u32 wait); // wait: not masked in the ROM
};

#define ROMCOPYS(dst,src,size,line) RomCopy::Copy(dst,src,size,1,FILENAME,line)
// Small ROM records are copied into a 64-byte stack buffer first (every DB reader in the ROM does this).
#define ROMCOPY_BUFFER 0x40