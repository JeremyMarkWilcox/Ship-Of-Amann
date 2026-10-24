// String and memory helpers (strcpy, strcat, memcmp...).
// Code: src/lib/String.cpp

#pragma once

#ifdef PORTING
//for future porting - use available string libraries where applicable. 
#include <string.h>
#else

#include "typedefs.h"

// The game's own string/memory functions (src/lib/String.cpp, in ROM order).
// PORT: renamed N64* (were strcpy, strcmp, memset, ...) so they don't clash with the C library's,
// which don't behave quite the same (N64strcmp's sign, N64strncat's padding); const where they only read.
char* N64strcpy(char* dst, const char* src);
char* N64strncpy(char* dst, const char* src, s32 n);
char* N64strcat(char* dst, const char* src);               // was Ofunc_80098a34
char* N64strncat(char* dst, const char* src, s32 n);       // was Ofunc_80098a80
s32 N64strcmp(const char* a, const char* b);
s32 N64strncmp(const char* a, const char* b, s32 n);
s32 N64stricmp(const u8* a, const u8* b);                        // was Ofunc_80098c4c (ignores upper/lower case)
s32 N64strnicmp(const u8* a, const u8* b, s32 n);                // was Ofunc_80098d18
void* N64memset(void* dst, s32 value, s32 n);       // only the low byte of value is used
#endif
u8* N64memmove(u8* dst, const u8* src, s32 n);            // was Ofunc_80098e84 (copy that may overlap)
s32 N64memcmp(const u8* a, const u8* b, s32 n);                 // was Ofunc_80099030
u8 * uppercase(u8 *x);
inline char * uppercase(char *x){return (char*) uppercase((u8*)x);}
u8 * lowercase(u8 *x);
inline char * lowercase(char *x){return (char*) lowercase((u8*)x);}
#define CLEAR(x) N64memset(x,0,sizeof(*x))

// PORT: sprintf, strlen and memcpy are the C library's (the game declared them itself, with char*
// where the C library has const char*); libultra's bzero is memset with 0.
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
inline void bzero(void* dst, size_t n) { ::memset(dst, 0, n); }   // MSVC's C library has no bzero
#else
#include <strings.h>   // PORT: glibc and macOS have bzero already
#endif

//copy the string and a null terminator to end of destination.
#define STRCPYSafe(dst,src) N64strncpy(dst,src,sizeof(dst)); \
                            dst[sizeof(dst)-1]='\0'
//copying macro
#define COPY(dst,src) memcpy(dst,src,sizeof(*dst))