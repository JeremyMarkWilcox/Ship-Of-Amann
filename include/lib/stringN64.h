// String and memory helpers (strcpy, strcat, memcmp...).
// Code: src/lib/String.cpp

#pragma once

#ifdef PORTING
//for future porting - use available string libraries where applicable. 
#include <string.h>
#else

#include "typedefs.h"

// The game's own string/memory functions (src/lib/String.cpp, in ROM order).
char* strcpy(char* dst, char* src);
char* strncpy(char* dst, char* src, s32 n);
char* strcat(char* dst, char* src);               // was Ofunc_80098a34
char* strncat(char* dst, char* src, s32 n);       // was Ofunc_80098a80
s32 strcmp(char* a, char* b);
s32 strncmp(char* a, char* b, s32 n);
s32 stricmp(u8* a, u8* b);                        // was Ofunc_80098c4c (ignores upper/lower case)
s32 strnicmp(u8* a, u8* b, s32 n);                // was Ofunc_80098d18
void* memset(void* dst, s32 value, s32 n);       // only the low byte of value is used
#endif
u8* memmove(u8* dst, u8* src, s32 n);            // was Ofunc_80098e84 (copy that may overlap)
s32 memcmp(u8* a, u8* b, s32 n);                 // was Ofunc_80099030
u8 * uppercase(u8 *x);
inline char * uppercase(char *x){return (char*) uppercase((u8*)x);}
u8 * lowercase(u8 *x);
inline char * lowercase(char *x){return (char*) lowercase((u8*)x);}
#define CLEAR(x) memset(x,0,sizeof(*x))

extern int sprintf(char* buff, char* fmt,...);
extern u32 strlen(char*);
extern void * memcpy(void *dst,void *src,size_t len);

//copy the string and a null terminator to end of destination.
#define STRCPYSafe(dst,src) strncpy(dst,src,sizeof(dst)); \
                            dst[sizeof(dst)-1]='\0'
//copying macro
#define COPY(dst,src) memcpy(dst,src,sizeof(*dst))