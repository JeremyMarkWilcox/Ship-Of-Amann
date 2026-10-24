// =============================================================================
// Library: the game's own string and memory functions
//
// The game does not use a C library for these; it has its own small versions
// of strcpy, strcmp, memset and friends. The "i" versions compare letters
// without caring about upper or lower case (A-Z count as a-z).
//
// Compare functions return 1, -1 or 0, like the C library (only the sign
// matters).
//
// Used by: almost everything (names, menus, save files, dialogue).
//
// ROM: 0x8FB20-0x90270 (Rev 1); yaml name "string"
//
// BUILD: string 8fb20   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All 13 functions match.
// What helped: walk the argument pointers themselves and keep the start for
// the return value; the plain loops (`while (*src && i < n) *dst++ = *src++;`)
// match the ROM once the flags were settled.
// =============================================================================

#include "lib/stringN64.h"

// Copy the text `src` (with its ending 0) to `dst`. Returns `dst`.
char* N64strcpy(char* dst, const char* src) {
    char* start = dst;
    char c = *src;
    while (c) {
        src++;
        *dst = c;
        c = *src;
        dst++;
    }
    *dst = 0;
    return start;
}

// Copy at most `n` characters of `src` to `dst`, and fill the rest of the
// `n` characters with 0. Returns `dst`.
char* N64strncpy(char* dst, const char* src, s32 n) {
    char* start = dst;
    s32 i = 0;
    while (*src && i < n) {
        *dst++ = *src++;
        i++;
    }
    for (; i < n; i++) *dst++ = 0;   // fill the rest of the n characters with 0
    return start;
}

// Add the text `src` to the end of `dst`. Returns `dst`.
char* N64strcat(char* dst, const char* src) {
    char* start = dst;
    while (*dst) dst++;          // find the end of dst
    char c = *src;
    while (c) {
        src++;
        *dst = c;
        c = *src;
        dst++;
    }
    *dst = 0;
    return start;
}

// Add at most `n` characters of `src` to the end of `dst`, then fill up to
// `n` characters with 0. Returns `dst`.
char* N64strncat(char* dst, const char* src, s32 n) {
    char* start = dst;
    while (*dst) dst++;          // find the end of dst
    s32 i = 0;
    while (*src && i < n) {
        *dst++ = *src++;
        i++;
    }
    for (; i < n; i++) *dst++ = 0;   // fill the rest of the n characters with 0
    return start;
}

// Compare two texts.
s32 N64strcmp(const char* a, const char* b) {
    s32 diff = 0;
    while (*a != 0 && *b != 0 && diff == 0) {
        diff = *a - *b;
        b++;
        a++;
    }
    if (*a == 0 && *b != 0) diff = -1;        // a is shorter
    else if (*a != 0 && *b == 0) diff = 1;    // b is shorter
    else if (diff > 0) diff = 1;
    else if (diff < 0) diff = -1;
    return diff;
}

// Compare at most `n` characters of two texts.
s32 N64strncmp(const char* a, const char* b, s32 n) {
    s32 diff = 0;
    s32 i = 0;
    while (*a != 0 && *b != 0 && i < n && diff == 0) {
        diff = *a - *b;
        b++;
        a++;
        i++;
    }
    if (*a == 0 && *b != 0) diff = -1;        // a is shorter
    else if (*a != 0 && *b == 0) diff = 1;    // b is shorter
    else if (diff > 0) diff = 1;
    else if (diff < 0) diff = -1;
    return diff;
}

// Make an upper case letter lower case; other characters stay the same.
#define TO_LOWER(c) (((u8)((c) - 'A') < 26) ? (u8)((c) + ('a' - 'A')) : (u8)(c))

// Compare two texts, ignoring upper/lower case.
s32 N64stricmp(const u8* a, const u8* b) {
    s32 diff = 0;
    while (*a != 0 && *b != 0 && diff == 0) {
        u8 ca = TO_LOWER(*a);
        a++;
        u8 cb = TO_LOWER(*b);
        b++;
        diff = ca - cb;
    }
    if (*a == 0 && *b != 0) diff = -1;        // a is shorter
    else if (*a != 0 && *b == 0) diff = 1;    // b is shorter
    else if (diff > 0) diff = 1;
    else if (diff < 0) diff = -1;
    return diff;
}

// Compare at most `n` characters of two texts, ignoring upper/lower case.
s32 N64strnicmp(const u8* a, const u8* b, s32 n) {
    s32 diff = 0;
    s32 i = 0;
    while (*a != 0 && *b != 0 && i < n && diff == 0) {
        u8 ca = TO_LOWER(*a);
        a++;
        u8 cb = TO_LOWER(*b);
        b++;
        diff = ca - cb;
        i++;
    }
    if (*a == 0 && *b != 0) diff = -1;        // a is shorter
    else if (*a != 0 && *b == 0) diff = 1;    // b is shorter
    else if (diff > 0) diff = 1;
    else if (diff < 0) diff = -1;
    return diff;
}

// Fill `n` bytes at `dst` with `value` (only its low byte is used). Returns `dst`.
// (Eight bytes per loop step, then the rest one by one.)
void* N64memset(void* dst, s32 value, s32 n) {
    u8* d = (u8*)dst;
    s32 n8 = n - (n & 7);        // the part that is a multiple of 8
    s32 i = 0;
    if (n8 > 0) {
        do {
            *d++ = value; *d++ = value; *d++ = value; *d++ = value;
            *d++ = value; *d++ = value; *d++ = value; *d++ = value;
            i += 8;
        } while (i < n8);
    }
    if (i < n) {
        i = n - i;                // now: bytes still to fill
        do {
            *d = value;
            i--;
            d++;
        } while (i != 0);
    }
    return dst;
}

// Copy `n` bytes from `src` to `dst`; works even if the two overlap.
// Returns `dst`.
u8* N64memmove(u8* dst, const u8* src, s32 n) {
    u8* d = dst;
    s32 i;
    s32 end;
    // PORT: compare the full addresses (was (s32) casts; on the N64 both were KSEG0 addresses,
    // which a signed 32-bit compare orders the same way)
    if ((uintptr_t)src >= (uintptr_t)dst) {
        // copy forwards: 8 bytes at a time, then the rest one by one
        end = n - (n & 7);
        for (i = 0; i < end; i += 8) {
            *d++ = *src++; *d++ = *src++; *d++ = *src++; *d++ = *src++;
            *d++ = *src++; *d++ = *src++; *d++ = *src++; *d++ = *src++;
        }
        end = n;
        for (; i < end; i++) *d++ = *src++;
    } else {
        // copy backwards, from the last byte: first the odd bytes one by one,
        // then 8 at a time
        i = n - 1;
        end = n - (n & 7);
        d += i;
        src += i;
        for (; i >= end; i--) *d-- = *src--;
        for (; i >= 0; i -= 8) {
            *d-- = *src--; *d-- = *src--; *d-- = *src--; *d-- = *src--;
            *d-- = *src--; *d-- = *src--; *d-- = *src--; *d-- = *src--;
        }
    }
    return dst;
}

// Compare `n` bytes of two memory blocks.
s32 N64memcmp(const u8* a, const u8* b, s32 n) {
    s32 diff = 0;
    for (s32 i = 0; i < n && diff == 0; i++) diff = *a++ - *b++;
    if (diff > 0) diff = 1;
    else if (diff < 0) diff = -1;
    return diff;
}

// Make all letters of `text` upper case. Returns `text`.
u8* uppercase(u8* text) {
    for (u8* p = text; *p; p++) {
        if ((u8)(*p - 'a') < 26) *p -= 'a' - 'A';
    }
    return text;
}

// Make all letters of `text` lower case. Returns `text`.
u8* lowercase(u8* text) {
    for (u8* p = text; *p; p++) {
        if ((u8)(*p - 'A') < 26) *p += 'a' - 'A';
    }
    return text;
}
