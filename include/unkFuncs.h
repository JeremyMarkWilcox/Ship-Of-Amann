// Functions whose real header is not known yet (mostly unused copy and compare helpers from other builds).
// Code: none in C++ yet.

#pragma once

#include "typedefs.h"

// abandoned code. towards start of decompression funcs. Related?
// (They look like the LZO library's helpers: checksum, memcmp/memcpy/memmove/memset, a setup check, compression.)

void * ret_a0(void *X);
int ofunc_sub_800a8ff8(void *x,u32 y);
bool IsNotZero(u32 x);
char * Ofunc_get_1point06(void);
u32 Ofunc_get_0x1060(void);
char * Ofunc_get_1point06_2(void);
char * ofunc_get_Nov_29_1999(void);
char * Ofunc_get_1point06_3(void);
char * ofunc_get_Nov_29_1999_1(void);
u32 Ofunc_800a908c(u32 adler,u8 *buf,u32 len); // an Adler-32 checksum (mod 65521)
int ofunc_800a9250(u8 *a,u8 *b,int len); // memcmp
u8 * ofunc_800a9284(u8 *dest,u8 *src,int len); // memcpy
u8 * Ofunc_800a92bc(u8 *dest,u8 *src,int len); // memmove
void memset_unused(u8 *dest,u8 value,int len);
u32 ret1(void);
u32 ret1_800A9350(void);
bool ofunc_sub_800a9358(void);
s32 ofunc_sub_800a95b0(void);
bool ret_some_bool(void);
bool ofunc_sub_800a96e0(int *test); // false if test holds -3, -2, -1
// checks a version (not 0) and nine type sizes (each -1 or the expected size); 0 = OK, -1 = not
s32 Ofunc_800a971c(s32 version,s32 size1,s32 size2,s32 size3,int size4,int size5,
                  int size6,int size7,int size8,int size9);
u8 * ofunc_sub_800a981c(u8 *in,int inLen,u8 *out,u8 **outLen,int work);
u32 Ofunc_800a9bb8(u8 *in,u8 *inLen,u8 *out,u8 **outLen,u32 work); // compress (inputs over 13 bytes use ofunc_sub_800a981c)

