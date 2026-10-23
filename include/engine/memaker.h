// MemoryMaker: a copy of the save data kept in RAM (like the save file, without the screenshot).
// Code: src/engine/MemoryMaker.cpp

#pragma once

#include "typedefs.h"
#include "globals.h"

/* same as SaveDatStruct, but no Screenshot */
struct MemoryMakerStruct { 
    struct SavePartyHeader header;
    u8 unk0x20[32];
    struct mapFloatDat mapData;
    u8 unk0x6c[20];
    u8 flags[640];
    u8 minimapDat[64];
    u8 gameState[1984];
    u8 voxelChart[256];
};

//only ran if there is no Expansion pak (aka gExpPakFlag is 0)
// A struct of static functions, not a namespace: the SN compiler has no namespaces.
struct MemoryMaker {
static void Init(void);
static void Free(void);
static void Unload(void);
static void Reload(void);
static void NoopA(void);
static void NoopB(void);    
};
