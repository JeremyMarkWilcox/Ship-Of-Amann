// =============================================================================
// Library: miniLZO 1.06 ("LZ01"): LZO1X compression and decompression
//
// miniLZO/LZO: Copyright (C) 1996-1999 Markus Franz Xaver Johannes Oberhumer. LZO is free
// software under the GNU General Public License, version 2 or later; this file re-creates its
// code to match the ROM and carries the same licence (THIRD_PARTY.md).
//
// The game packs much of its data with LZO1X, from Markus Oberhumer's LZO
// library. This file is miniLZO (minilzo.c), LZO's one-file version 1.06
// (Nov 29 1999; the ROM has both strings). In order:
//   - small helpers, version strings and adler32 (unused by the game)
//   - lzo_memcmp/memcpy/memmove/memset (unused)
//   - the start-up self test (__lzo_init2 and _lzo_config_check; unused)
//   - the LZO1X-1 compressor (unused: the game only unpacks)
//   - decompress_LZ01: the fast decompressor (trusts the data)
//   - LZ01_func_2:     the "safe" decompressor (checks reads and writes)
// It is written in LZO's own style, with gotos: the compiled code follows
// that layout exactly.
//
// The packed data is a stream of commands. Each command byte says either
// "copy the next t bytes" (literals) or "copy t bytes from `distance` bytes
// back in the output" (a match). The low 2 bits of a match tell how many
// literals (0-3) follow it.
//
// Used by: the Borg asset loader and romstrings (decompress_LZ01).
//
// The self test's three variables (__lzo_init_done, and the x[] array and its
// size xn of _lzo_config_check) belong to this file but stay in the data
// block for now (declared extern below).
//
// ROM: 0x9FF50-0xA12F0 (Rev 1); yaml name "LZ01" (the yaml piece used to start
// at 0xA0C4C, with decompress_LZ01)
// BUILD: LZ01 9ff50   (yaml file name, ROM start: this file is finished and built into the ROM)
//
// All 25 functions match. lzo_adler32 needed the assembler to move `multu` out of
// branch delay slots, as SN's asn64 does (added to modern-asn64.py, see CLAUDE.md).
// =============================================================================

#include "lib/decompress.h"
#include "lib/stringN64.h"

// LZO's return codes.
#define LZO_E_OK                    0
#define LZO_E_ERROR                (-1)
#define LZO_E_INPUT_OVERRUN        (-4)
#define LZO_E_OUTPUT_OVERRUN       (-5)
#define LZO_E_LOOKBEHIND_OVERRUN   (-6)
#define LZO_E_EOF_NOT_FOUND        (-7)
#define LZO_E_INPUT_NOT_CONSUMED   (-8)

#define LZO_VERSION         0x1060
#define LZO_VERSION_STRING  "1.06"
#define LZO_VERSION_DATE    "Nov 29 1999"

// LZO1X match kinds: the longest short match, and the farthest distances.
#define M2_MAX_LEN      8
#define M4_MAX_LEN      9
#define M2_MAX_OFFSET   0x0800
#define M3_MAX_OFFSET   0x4000
#define M4_MAX_OFFSET   0xbfff
#define M3_MARKER       32
#define M4_MARKER       16

// The compressor's dictionary: 2^14 entries, each the last place a 3-byte
// sequence with that hash was seen.
#define D_MASK          0x3fff
#define D_HIGH          ((D_MASK >> 1) + 1)

// __lzo_assert() as the retail library builds it: 1 if true, else 0.
#define __lzo_assert(x) ((x) ? 1 : 0)

// The self test's variables, kept in the data block (see the header).
int __lzo_init_done;  // PORT: was extern (N64 data block). zero in the ROM too (0xE5654)
u32 lzo_config_xn;   // "static unsigned xn = 3" in _lzo_config_check  // PORT: was extern (N64 data block). initial values from ROM 0xE5650, filled at start-up (port/data_image.h)
int lzo_config_x[3];   // "static int x[3]" in _lzo_config_check  // PORT: was extern (N64 data block). zero-filled (bss) on the N64 too

// A pointer as a number.
// PORT: uintptr_t (was u32: a pointer doesn't fit in 32 bits on 64-bit)
uintptr_t __lzo_ptr_linear(const void* ptr) {
    return (uintptr_t)ptr;
}

// How many bytes from ptr to the next multiple of `size`.
u32 __lzo_align_gap(const void* ptr, u32 size) {
    uintptr_t p = __lzo_ptr_linear(ptr);   // PORT: uintptr_t (was u32); the gap itself still fits in u32
    u32 s = size - 1;
    return (u32)(((p + s) / size) * size - p);
}

// 1 if expr is true, else 0.
int lzo_assert(int expr) {
    return (expr) ? 1 : 0;
}

// The library's "copyright" (in miniLZO just its version string).
const u8* lzo_copyright(void) {
    // (LZO has this array at file level; as a C++ global it would be placed
    // after the other constants, so it lives here.)
    static const u8 __lzo_copyright[] = LZO_VERSION_STRING;
    return __lzo_copyright;
}

// The library version as a number.
u32 lzo_version(void) {
    return LZO_VERSION;
}

// The version as text.
const char* lzo_version_string(void) {
    return LZO_VERSION_STRING;
}

// The release date as text.
const char* lzo_version_date(void) {
    return LZO_VERSION_DATE;
}

// The same two again (LZO keeps both names).
const char* _lzo_version_string(void) {
    return LZO_VERSION_STRING;
}

// The date of this LZO version (second name).
const char* _lzo_version_date(void) {
    return LZO_VERSION_DATE;
}

#define LZO_BASE 65521u     // the largest prime below 65536
#define LZO_NMAX 5552       // bytes that can be summed before s2 might overflow
#define LZO_DO1(buf, i)  { s1 += buf[i]; s2 += s1; }
#define LZO_DO2(buf, i)  LZO_DO1(buf, i); LZO_DO1(buf, i + 1);
#define LZO_DO4(buf, i)  LZO_DO2(buf, i); LZO_DO2(buf, i + 2);
#define LZO_DO8(buf, i)  LZO_DO4(buf, i); LZO_DO4(buf, i + 4);
#define LZO_DO16(buf, i) LZO_DO8(buf, i); LZO_DO8(buf, i + 8);

// The Adler-32 checksum of len bytes at buf, continuing from `adler`.
u32 lzo_adler32(u32 adler, const u8* buf, u32 len) {
    u32 s1 = adler & 0xffff;
    u32 s2 = (adler >> 16) & 0xffff;
    int k;

    if (buf == NULL) return 1;

    while (len > 0) {
        k = len < LZO_NMAX ? (int)len : LZO_NMAX;
        len -= k;
        if (k >= 16) do {
            LZO_DO16(buf, 0);
            buf += 16;
            k -= 16;
        } while (k >= 16);
        if (k != 0) do {
            s1 += *buf++;
            s2 += s1;
        } while (--k > 0);
        s1 %= LZO_BASE;
        s2 %= LZO_BASE;
    }
    return (s2 << 16) | s1;
}

// Compare len bytes; returns the first difference, or 0.
int lzo_memcmp(const void* s1, const void* s2, u32 len) {
    const u8* p1 = (const u8*)s1;
    const u8* p2 = (const u8*)s2;
    int d;

    if (len > 0) do {
        d = *p1 - *p2;
        if (d != 0) return d;
        p1++;
        p2++;
    } while (--len > 0);
    return 0;
}

// Copy len bytes (the areas must not overlap).
void* lzo_memcpy(void* dest, const void* src, u32 len) {
    u8* p1 = (u8*)dest;
    const u8* p2 = (const u8*)src;

    if (len <= 0 || p1 == p2) return dest;
    do *p1++ = *p2++; while (--len > 0);
    return dest;
}

// Copy len bytes; the areas may overlap.
void* lzo_memmove(void* dest, const void* src, u32 len) {
    u8* p1 = (u8*)dest;
    const u8* p2 = (const u8*)src;

    if (len <= 0 || p1 == p2) return dest;

    if (p1 < p2) {
        do *p1++ = *p2++; while (--len > 0);
    } else {
        p1 += len;
        p2 += len;
        do *--p1 = *--p2; while (--len > 0);
    }
    return dest;
}

// Fill len bytes with c.
void* lzo_memset(void* s, int c, u32 len) {
    u8* p = (u8*)s;

    if (len > 0) do *p++ = (u8)c; while (--len > 0);
    return s;
}

// The self test. It checks that the compiler's types and pointers behave
// as LZO expects. (Unused by the game.)

// Checks the integer types (always passes: decided when compiling).
static int basic_integral_check(void) {
    return 1;       // (all its checks are decided when compiling)
}

// Checks the pointer types (always passes).
static int basic_ptr_check(void) {
    return 1;
}

// One pointer-sized slot of any kind.
union lzo_full_align_t {
    unsigned short a_ushort;
    unsigned int a_uint;
    unsigned long a_ulong;
    u32 a_lzo_uint;
    void* a_lzo_voidp;
    char* a_charp;
    u8* a_lzo_bytep;
    u8** a_lzo_bytepp;
};

// Checks pointer arithmetic and alignment.
static int ptr_check(void) {
    int r = 1;
    int i;
    // The game's compiler gave every local array a 64-byte stack slot; the
    // sizes below make GCC 2.95.2 build the same stack frame.
    char _wrkmem[64];       // LZO: 10 pointers + one lzo_full_align_t
    u8* wrkmem;
    u8** dict;
    u8 x[64];               // LZO: 4 * sizeof(lzo_full_align_t) = 16
    long d;
    lzo_full_align_t a;

    for (i = 0; i < 16; i++) x[i] = (u8)i;

    wrkmem = (u8*)_wrkmem + __lzo_align_gap(_wrkmem, sizeof(lzo_full_align_t));
    dict = (u8**)wrkmem;

    d = (long)((const u8*)dict - (const u8*)_wrkmem);
    r &= __lzo_assert(d >= 0);
    r &= __lzo_assert(d < (long)sizeof(lzo_full_align_t));

    lzo_memset(&a, 0xff, sizeof(a));
    r &= __lzo_assert(a.a_ushort == 0xffff);
    r &= __lzo_assert(a.a_uint == 0xffffffff);
    r &= __lzo_assert(a.a_ulong == 0xffffffff);
    r &= __lzo_assert(a.a_lzo_uint == 0xffffffff);

    if (r == 1) {
        for (i = 0; i < 8; i++)
            r &= __lzo_assert((const void*)&dict[i] == (const void*)&wrkmem[i * sizeof(u8*)]);
    }

    lzo_memset(&a, 0, sizeof(a));
    r &= __lzo_assert(a.a_charp == NULL);
    r &= __lzo_assert(a.a_lzo_bytep == NULL);
    r &= __lzo_assert(NULL == (void*)0);
    if (r == 1) {
        for (i = 0; i < 10; i++) dict[i] = wrkmem;
        lzo_memset(dict + 1, 0, 8 * sizeof(dict[0]));
        r &= __lzo_assert(dict[0] == wrkmem);
        for (i = 1; i < 9; i++) r &= __lzo_assert(dict[i] == NULL);
        r &= __lzo_assert(dict[9] == wrkmem);
    }

    if (r == 1) {
        unsigned k = 1;
        const unsigned n = (unsigned)sizeof(u32);
        u8* p0;
        u8* p1;

        k += __lzo_align_gap(&x[k], n);
        p0 = (u8*)&x[k];
        r &= __lzo_assert(((uintptr_t)p0 & (n - 1)) == 0);   // PORT: uintptr_t (was u32); only the low bits are tested

        r &= __lzo_assert(k >= 1);
        p1 = (u8*)&x[1];
        r &= __lzo_assert(p0 >= p1);

        r &= __lzo_assert(k < 1 + n);
        p1 = (u8*)&x[1 + n];
        r &= __lzo_assert(p0 < p1);

        if (r == 1) {
            u32 v0, v1;
            v0 = *(u32*)&x[k];
            v1 = *(u32*)&x[k + n];
            r &= __lzo_assert(v0 > 0);
            r &= __lzo_assert(v1 > 0);
        }
    }
    return r;
}

static int schedule_insns_bug(void);
static int strength_reduce_bug(int* x);

// The whole self test: 0 (LZO_E_OK) if the compiler is fine.
int _lzo_config_check(void) {
    int r = 1;
    int i;
    union {
        u32 a;
        unsigned short b;
        u32 aa[4];
        unsigned char x[64];    // LZO: 4 * sizeof(lzo_full_align_t) = 16 (64: stack slot)
    } u;

    r &= basic_integral_check();
    r &= basic_ptr_check();
    if (r != 1) return LZO_E_ERROR;

    for (i = 0; i < 16; i++) u.x[i] = (u8)i;
    // (here LZO checks the byte order of u; for this build the check is
    // decided when compiling, and true)
    r &= __lzo_assert(1);

    // GCC's schedule-insns bug
    if (r == 1) {
        r &= __lzo_assert(!schedule_insns_bug());
    }

    // GCC's strength-reduce bug
    if (r == 1) {
        unsigned j;
        for (j = 0; j < lzo_config_xn; j++) lzo_config_x[j] = (int)j - 3;
        r &= __lzo_assert(!strength_reduce_bug(lzo_config_x));
    }

    if (r == 1) r &= ptr_check();

    return r == 1 ? LZO_E_OK : LZO_E_ERROR;
}

// Old GCC versions scheduled this wrongly.
static int schedule_insns_bug(void) {
    const int clone[] = {1, 2, 0};
    const int* q;
    q = clone;
    return (*q) ? 0 : 1;
}

// Old GCC versions compiled the loop that fills x wrongly.
static int strength_reduce_bug(int* x) {
    return x[0] != -3 || x[1] != -2 || x[2] != -1;
}

// LZO's start-up call (lzo_init()): the caller passes the sizes of its types,
// or -1. Returns 0 (LZO_E_OK) if everything fits.
int __lzo_init2(unsigned v, int s1, int s2, int s3, int s4, int s5,
                int s6, int s7, int s8, int s9) {
    int r;

    __lzo_init_done = 1;

    if (v == 0) return LZO_E_ERROR;

    r = (s1 == -1 || s1 == (int)sizeof(short)) &&
        (s2 == -1 || s2 == (int)sizeof(int)) &&
        (s3 == -1 || s3 == (int)sizeof(long)) &&
        (s4 == -1 || s4 == (int)sizeof(u32)) &&
        (s5 == -1 || s5 == (int)sizeof(u32)) &&
        (s6 == -1 || s6 == (int)sizeof(u8*)) &&
        (s7 == -1 || s7 == (int)sizeof(char*)) &&
        (s8 == -1 || s8 == (int)sizeof(void*)) &&
        (s9 == -1 || s9 == (int)sizeof(void*));
    if (!r) return LZO_E_ERROR;

    r = _lzo_config_check();
    if (r != LZO_E_OK) return r;

    return r;
}

// The LZO1X-1 compressor's main loop. Packs in_len bytes at `in` to `out`
// (*out_len gets the size) and returns how many bytes at the end are left as
// literals for lzo1x_1_compress() to add. wrkmem is the dictionary.
static u32 do_compress(const u8* in, u32 in_len, u8* out, u32* out_len, void* wrkmem) {
    const u8* ip;
    u8* op;
    const u8* const in_end = in + in_len;
    const u8* const ip_end = in + in_len - M2_MAX_LEN - 5;
    const u8* ii;
    const u8** const dict = (const u8**)wrkmem;

    op = out;
    ip = in;
    ii = ip;

    ip += 4;
    for (;;) {
        const u8* m_pos;
        u32 m_off;
        u32 m_len;
        u32 dindex;

        // hash the next 3 bytes, and look for an earlier place with the same hash
        dindex = ((0x21 * (((((((u32)ip[3] << 6) ^ ip[2]) << 5) ^ ip[1]) << 5) ^ ip[0])) >> 5) & D_MASK;
        m_pos = dict[dindex];
        if (m_pos < in || (m_off = (u32)(ip - m_pos)) <= 0 || m_off > M4_MAX_OFFSET)
            goto literal;
        if (m_off <= M2_MAX_OFFSET || m_pos[3] == ip[3])
            goto try_match;
        // a second try, with another hash
        dindex = (dindex & (D_MASK & 0x7ff)) ^ (D_HIGH | 0x1f);
        m_pos = dict[dindex];
        if (m_pos < in || (m_off = (u32)(ip - m_pos)) <= 0 || m_off > M4_MAX_OFFSET)
            goto literal;
        if (m_off <= M2_MAX_OFFSET || m_pos[3] == ip[3])
            goto try_match;
        goto literal;

    try_match:
        if (m_pos[0] != ip[0] || m_pos[1] != ip[1]) {
        } else {
            if (m_pos[2] == ip[2]) {
                goto match;
            } else {
            }
        }

        // a literal
    literal:
        dict[dindex] = ip;
        ++ip;
        if (ip >= ip_end) break;
        continue;

        // a match
    match:
        dict[dindex] = ip;
        // store the literals before it
        if (ip - ii > 0) {
            u32 t = ip - ii;

            if (t <= 3)
                op[-2] |= (u8)t;
            else if (t <= 18)
                *op++ = (u8)(t - 3);
            else {
                u32 tt = t - 18;

                *op++ = 0;
                while (tt > 255) {
                    tt -= 255;
                    *op++ = 0;
                }
                *op++ = (u8)tt;
            }
            do *op++ = *ii++; while (--t > 0);
        }

        // code the match
        ip += 3;
        if (m_pos[3] != *ip++ || m_pos[4] != *ip++ || m_pos[5] != *ip++ ||
            m_pos[6] != *ip++ || m_pos[7] != *ip++ || m_pos[8] != *ip++) {
            --ip;
            m_len = ip - ii;

            if (m_off <= M2_MAX_OFFSET) {
                m_off -= 1;
                *op++ = (u8)(((m_len - 1) << 5) | ((m_off & 7) << 2));
                *op++ = (u8)(m_off >> 3);
            } else if (m_off <= M3_MAX_OFFSET) {
                m_off -= 1;
                *op++ = (u8)(M3_MARKER | (m_len - 2));
                goto m3_m4_offset;
            } else {
                m_off -= 0x4000;
                *op++ = (u8)(M4_MARKER | ((m_off & 0x4000) >> 11) | (m_len - 2));
                goto m3_m4_offset;
            }
        } else {
            {
                const u8* end = in_end;
                const u8* m = m_pos + M2_MAX_LEN + 1;
                while (ip < end && *m == *ip) m++, ip++;
                m_len = (ip - ii);
            }

            if (m_off <= M3_MAX_OFFSET) {
                m_off -= 1;
                if (m_len <= 33)
                    *op++ = (u8)(M3_MARKER | (m_len - 2));
                else {
                    m_len -= 33;
                    *op++ = M3_MARKER | 0;
                    goto m3_m4_len;
                }
            } else {
                m_off -= 0x4000;
                if (m_len <= M4_MAX_LEN)
                    *op++ = (u8)(M4_MARKER | ((m_off & 0x4000) >> 11) | (m_len - 2));
                else {
                    m_len -= M4_MAX_LEN;
                    *op++ = (u8)(M4_MARKER | ((m_off & 0x4000) >> 11));
                m3_m4_len:
                    while (m_len > 255) {
                        m_len -= 255;
                        *op++ = 0;
                    }
                    *op++ = (u8)m_len;
                }
            }

        m3_m4_offset:
            *op++ = (u8)((m_off & 63) << 2);
            *op++ = (u8)(m_off >> 6);
        }

        ii = ip;
        if (ip >= ip_end) break;
    }

    *out_len = op - out;
    return in_end - ii;
}

// Compress in_len bytes at `in` into `out` (LZO1X-1). *out_len gets the
// packed size. wrkmem: 64 KB for the dictionary. (Unused by the game.)
int lzo1x_1_compress(const u8* in, u32 in_len, u8* out, u32* out_len, void* wrkmem) {
    u8* op = out;
    u32 t;

    if (in_len <= M2_MAX_LEN + 5)
        t = in_len;
    else {
        t = do_compress(in, in_len, op, out_len, wrkmem);
        op += *out_len;
    }

    if (t > 0) {
        const u8* ii = in + in_len - t;

        if (op == out && t <= 238)
            *op++ = (u8)(17 + t);
        else if (t <= 3)
            op[-2] |= (u8)t;
        else if (t <= 18)
            *op++ = (u8)(t - 3);
        else {
            u32 tt = t - 18;

            *op++ = 0;
            while (tt > 255) {
                tt -= 255;
                *op++ = 0;
            }
            *op++ = (u8)tt;
        }
        do *op++ = *ii++; while (--t > 0);
    }

    // the end marker: an M4 match with distance 0
    *op++ = M4_MARKER | 1;
    *op++ = 0;
    *op++ = 0;

    *out_len = op - out;
    return LZO_E_OK;
}

// Decompress compSize bytes at compDat into OutDat. *OutSize gets the output
// size. Returns LZO_E_OK, or how the input did not fit.
s32 decompress_LZ01(u8* compDat, u32 compSize, u8* OutDat, u32* OutSize, void* wrkmem) {
    u8* op;                 // output position
    u8* ip;                 // input position
    u32 t;                  // the current count
    u8* m_pos;              // where a match copies from
    u8* ip_end = compDat + compSize;

    *OutSize = 0;
    op = OutDat;
    ip = compDat;

    if (*ip > 17) {         // the stream starts with a literal run
        t = *ip++ - 17;
        if (t < 4) goto match_next;
        do *op++ = *ip++; while (--t > 0);
        goto first_literal_run;
    }

    while (true) {
        t = *ip++;
        if (t >= 16) goto match;
        // a literal run
        if (t == 0) {
            while (*ip == 0) {
                t += 255;
                ip++;
            }
            t += 15 + *ip++;
        }
        // copy literals
        *op++ = *ip++;
        *op++ = *ip++;
        *op++ = *ip++;
        do *op++ = *ip++; while (--t > 0);

    first_literal_run:
        t = *ip++;
        if (t >= 16) goto match;
        m_pos = op - (1 + M2_MAX_OFFSET);
        m_pos -= t >> 2;
        m_pos -= *ip++ << 2;
        *op++ = *m_pos++;
        *op++ = *m_pos++;
        *op++ = *m_pos;
        goto match_done;

        // the matches
        while (true) {
        match:
            if (t >= 64) {                  // M2: short distance
                m_pos = op - 1;
                m_pos -= (t >> 2) & 7;
                m_pos -= *ip++ << 3;
                t = (t >> 5) - 1;
                goto copy_match;
            } else if (t >= 32) {           // M3: distance up to 16 KB
                t &= 31;
                if (t == 0) {
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                    }
                    t += 31 + *ip++;
                }
                m_pos = op - 1;
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
            } else if (t >= 16) {           // M4: distance up to 48 KB, or the end
                m_pos = op;
                m_pos -= (t & 8) << 11;
                t &= 7;
                if (t == 0) {
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                    }
                    t += 7 + *ip++;
                }
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
                if (m_pos == op) goto eof_found;
                m_pos -= 0x4000;
            } else {                        // M1: two bytes, short distance
                m_pos = op - 1;
                m_pos -= t >> 2;
                m_pos -= *ip++ << 2;
                *op++ = *m_pos++;
                *op++ = *m_pos;
                goto match_done;
            }

            // copy the match
        copy_match:
            *op++ = *m_pos++;
            *op++ = *m_pos++;
            do *op++ = *m_pos++; while (--t > 0);

        match_done:
            t = ip[-2] & 3;                 // literals after the match
            if (t == 0) break;

        match_next:
            do *op++ = *ip++; while (--t > 0);
            t = *ip++;
        }
    }

eof_found:
    *OutSize = op - OutDat;
    return (ip == ip_end ? LZO_E_OK
            : (ip < ip_end ? LZO_E_INPUT_NOT_CONSUMED : LZO_E_INPUT_OVERRUN));
}

// The "safe" decompressor: like decompress_LZ01, but it stops with an error
// code instead of reading past the input, writing past the output (only
// checked for the short matches in this LZO version) or copying from before
// the start of the output. *OutSize is the output space on entry, and the
// output size on return.
s32 LZ01_func_2(u8* compDat, u32 compSize, u8* OutDat, u32* OutSize) {
    u8* op;
    u8* ip;
    u32 t;
    u8* m_pos;
    u8* ip_end = compDat + compSize;
    u8* op_end = OutDat + *OutSize;

    *OutSize = 0;
    op = OutDat;
    ip = compDat;

    if (*ip > 17) {
        t = *ip++ - 17;
        if (t < 4) goto match_next;
        do *op++ = *ip++; while (--t > 0);
        goto first_literal_run;
    }

    while (ip < ip_end) {
        t = *ip++;
        if (t >= 16) goto match;
        if (t == 0) {
            if (ip_end == ip) goto input_overrun;
            while (*ip == 0) {
                t += 255;
                ip++;
                if (ip_end == ip) goto input_overrun;
            }
            t += 15 + *ip++;
        }
        *op++ = *ip++;
        *op++ = *ip++;
        *op++ = *ip++;
        do *op++ = *ip++; while (--t > 0);

    first_literal_run:
        t = *ip++;
        if (t >= 16) goto match;
        m_pos = op - (1 + M2_MAX_OFFSET);
        m_pos -= t >> 2;
        m_pos -= *ip++ << 2;
        if (m_pos < OutDat) goto lookbehind_overrun;
        if ((u32)(op_end - op) < 3) goto output_overrun;
        *op++ = *m_pos++;
        *op++ = *m_pos++;
        *op++ = *m_pos;
        goto match_done;

        while (ip < ip_end) {
        match:
            if (t >= 64) {                  // M2
                m_pos = op - 1;
                m_pos -= (t >> 2) & 7;
                m_pos -= *ip++ << 3;
                t = (t >> 5) - 1;
            } else if (t >= 32) {           // M3
                t &= 31;
                if (t == 0) {
                    if (ip_end == ip) goto input_overrun;
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                        if (ip_end == ip) goto input_overrun;
                    }
                    t += 31 + *ip++;
                }
                m_pos = op - 1;
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
            } else if (t >= 16) {           // M4, or the end
                m_pos = op;
                m_pos -= (t & 8) << 11;
                t &= 7;
                if (t == 0) {
                    if (ip_end == ip) goto input_overrun;
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                        if (ip_end == ip) goto input_overrun;
                    }
                    t += 7 + *ip++;
                }
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
                if (m_pos == op) goto eof_found;
                m_pos -= 0x4000;
            } else {                        // M1
                m_pos = op - 1;
                m_pos -= t >> 2;
                m_pos -= *ip++ << 2;
                if (m_pos < OutDat) goto lookbehind_overrun;
                if ((u32)(op_end - op) < 2) goto output_overrun;
                *op++ = *m_pos++;
                *op++ = *m_pos;
                goto match_done;
            }

            // copy the match
            if (m_pos < OutDat) goto lookbehind_overrun;
            *op++ = *m_pos++;
            *op++ = *m_pos++;
            do *op++ = *m_pos++; while (--t > 0);

        match_done:
            t = ip[-2] & 3;
            if (t == 0) break;

        match_next:
            do *op++ = *ip++; while (--t > 0);
            t = *ip++;
        }
    }

    // no end marker found
    *OutSize = op - OutDat;
    return LZO_E_EOF_NOT_FOUND;

eof_found:
    *OutSize = op - OutDat;
    return (ip == ip_end ? LZO_E_OK
            : (ip < ip_end ? LZO_E_INPUT_NOT_CONSUMED : LZO_E_INPUT_OVERRUN));

input_overrun:
    *OutSize = op - OutDat;
    return LZO_E_INPUT_OVERRUN;

output_overrun:
    *OutSize = op - OutDat;
    return LZO_E_OUTPUT_OVERRUN;

lookbehind_overrun:
    *OutSize = op - OutDat;
    return LZO_E_LOOKBEHIND_OVERRUN;
}

// PORT: fills this file's data-block globals at start-up (generated; see port/data_image.h).
#include "port/data/lib_LZ01.inc"
