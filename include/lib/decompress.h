// LZ decompression of ROM data.
// Code: src/lib/LZ01.cpp, src/lib/LZB.cpp

#pragma once

#include "typedefs.h"

s32 decompress_LZ01(u8 *compDat,u32 compSize,u8 *OutDat,u32 *OutSize,void *wrkmem=NULL); // LZO1X; wrkmem is unused (the ROM's callers pass 0)
s32 LZ01_func_2(u8 *compDat,u32 compSize,u8 *OutDat,u32 *OutSize); // LZO1X "safe" decompression; *OutSize = output space in, size out
s32 decompress_LZB(u8 *compDat,u32 CompSize,u8 *OutDat,u32 *outSize,void *wrkmem=NULL); // the ROM's callers pass a 5th argument 0, like decompress_LZ01
s32 LZB_func_2(u8 *src, u32 src_len, u8 *dst, s32 *dst_len);
s32 LZB_func_3(u8 *src, u32 src_len, u8 *dst, s32 *dst_len);