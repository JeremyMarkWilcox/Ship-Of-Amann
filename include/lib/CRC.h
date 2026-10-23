// CRC checksums (and their table).
// Code: src/lib/CRC.cpp, src/lib/CRCTable.cpp

#pragma once

#include "typedefs.h"

extern u32* gCRCTableP;
//"magic number" polynomial
#define CRC_POLY 0x4c11db7
#define CRC_TABLESIZE 0x100

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CRC {
    static u32 CalculateCheckSum32(void *dat,u32 size);
    static u8 VerifyChecksum(void *dat,u32 size);
    static void SetChecksum(void *dat,u32 size);
};

// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct CRCTable {
    static u32 addEntry(u32 index);
    static void Init(void);
    static void Free(void);
};