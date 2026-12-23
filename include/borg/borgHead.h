// What all Borg files share: the header, the file list in the ROM and compression (docs/formats/borg-common.md).
// Code: src/borg/BorgMain.cpp

#pragma once
#include "typedefs.h"


enum CompressType{
    Compress_None, //no compression, as is
    Compress_LZ01x, //used by text in ROM
    Compress_LZB   //used by most of Borg assets.
};

struct BorgListing {
    s16 Type; /* Borg type */
    s16 Compression; //uses CompressType.
    s32 compressed; /* size in ROM */
    s32 uncompressed; /* size in RAM */
    s32 Offset; /* index in in ROM DB */
};

struct borgHeader {
    s32 index;
    u32 unk;
};

//borgmain.cpp

void setBorgFlag(void);
void clearBorgFlag(void);
u32 Ofunc_getBorgTotal(void);
void SetBorgListing(void *listing, void *files);
u8 decompressBorg(void *romAddr, u32 compSize, u8 *borgfile, u32 outSize, s32 compression); // (compression is signed: the ROM's switch uses slti)
s16 get_borg_listing_type(s32 index);
s16 GetBorgItemInfo(BorgListing *itemInfo, s32 index);
borgHeader* getLoadedBorg(s32 index);
borgHeader * getBorgItem(s32 index);
void PrintBorgMemory(void);
s16 get_borg_index_count(s32 index); // PORT FIX: 16 bits (the ROM's count is a signed byte; see gBorgBytes)
u8 dec_borg_count(s32 index); // true when the data was freed (the ROM returns 1/0)
void borg0_func_a(void** data);
u8 borg0_func_b(void** header, void* data);
void Ofunc_borg0_free(void** header);
void * Ofunc_getborg(s32 index);