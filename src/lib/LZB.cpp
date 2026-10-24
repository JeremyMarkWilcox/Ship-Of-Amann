// =============================================================================
// Library: NRV2B decompression ("LZB")
//
// NRV2B/UCL: Copyright (C) 1996-2002 Markus Franz Xaver Johannes Oberhumer. UCL is free
// software under the GNU General Public License, version 2 or later; this file re-creates its
// code to match the ROM and carries the same licence (THIRD_PARTY.md).
//
// Most of the game's art is packed with NRV2B, from Markus Oberhumer's UCL
// library (the error codes -201/-205 are UCL's). The data mixes control bits
// with bytes: a 1 bit means "copy the next byte"; otherwise the following
// bits give a match: how far back in the output, and how many bytes to copy.
//
// UCL builds the same decompressor three times, with the control bits read
// 8, 16 (little-endian) or 32 (little-endian) at a time. The game uses only
// the 8-bit one; the other two are unused.
//
// Used by: the Borg asset loader (decompression of images and other files).
//
// ROM: 0xA12F0-0xA1B70 (Rev 1); yaml name "LZB"
// Status: all 3 functions match. (The literal loop must not be a `while`, or
// GCC moves its test to the bottom.)
// =============================================================================
// BUILD: LZB a12f0

#include "lib/decompress.h"

// UCL's return codes.
#define UCL_E_OK                     0
#define UCL_E_INPUT_OVERRUN       (-201)
#define UCL_E_INPUT_NOT_CONSUMED  (-205)

// Read one control bit. `bb` holds the bits not used yet, with a marker bit
// behind them; when only the marker is left, the next byte(s) are loaded.
#define getbit_8(bb)    (bb *= 2, bb & 0xff ? (bb >> 8) & 1 : ((bb = src[ilen++] * 2 + 1) >> 8) & 1)
#define getbit_le16(bb) (bb *= 2, bb & 0xffff ? (bb >> 16) & 1 \
                         : (ilen += 2, ((bb = (src[ilen - 2] + src[ilen - 1] * 256u) * 2 + 1) >> 16) & 1))
#define getbit_le32(bb, bc) (bc > 0 ? (bb >> --bc) & 1 \
                             : (bc = 31, \
                                bb = src[ilen] + src[ilen + 1] * 0x100 + src[ilen + 2] * 0x10000u + src[ilen + 3] * 0x1000000u, \
                                ilen += 4, (bb >> 31) & 1))

// x = the next bit, as statements (written this way to match the original: the bit is
// worked out straight into x; `x = getbit(bb)` goes through a temporary).
#define getbit_8_into(x)    bb *= 2; x = bb & 0xff ? (bb >> 8) & 1 : ((bb = src[ilen++] * 2 + 1) >> 8) & 1
#define getbit_le16_into(x) bb *= 2; x = bb & 0xffff ? (bb >> 16) & 1 \
                            : (ilen += 2, ((bb = (src[ilen - 2] + src[ilen - 1] * 256u) * 2 + 1) >> 16) & 1)
#define getbit_le32_into(x) x = getbit_le32(bb, bc)

// x = x * 2 + the next bit, in the steps the ROM takes (x * 2 first).
#define ADD_BIT_8(x)  { u32 twice = (x) * 2; u32 bit = getbit(bb); (x) = twice + bit; }
// The same for the 8-bit version (written this way to match the original, last resort, no
// code: the bit is pinned to $v0, so its refill puts the byte there too).
#define ADD_BIT_8_PINNED(x) { u32 twice = (x) * 2; u32 bit = getbit(bb); (x) = twice + bit; }
#define ADD_BIT_32(x) { u32 twice = (x) * 2; (x) = twice + getbit(bb); }

// (empty asm, last resort: it emits nothing, but the extra uses of m_off make the
// 16-bit version give m_off its register before ilen, as the ROM does)
// PORT: the empty asm is gone; M_OFF_HINT_ASM() expands to nothing, like the other two M_OFF_HINT()s
#define M_OFF_HINT_ASM()

// The decompressor itself (UCL's n2b_d.c), for one getbit().
#define NRV2B_DECOMPRESS_BODY                                               \
    u32 ilen = 0, olen = 0, last_m_off = 1;                                 \
    for (;;) {                                                              \
        u32 m_off, m_len;                                                   \
    literal:                                /* literal bytes */         \
        if (getbit(bb)) {                                                   \
            dst[olen++] = src[ilen++];                                      \
            goto literal;                                                   \
        }                                                                   \
        m_off = 1;                                                          \
        do {                                                                \
            ADD_BIT(m_off);                                                 \
        } while (getbit(bb) == 0);                                          \
        if (m_off == 2) {                   /* the same distance again */   \
            m_off = last_m_off;                                             \
        } else {                                                            \
            m_off = (m_off - 3) * 256 + src[ilen++];                        \
            if (m_off == 0xFFFFFFFF) break; /* end marker */                \
            last_m_off = ++m_off;                                           \
            M_OFF_HINT();                                                   \
        }                                                                   \
        GETBIT_INTO(m_len);                                                 \
        ADD_BIT(m_len);                                                     \
        if (m_len == 0) {                                                   \
            m_len++;                                                        \
            do {                                                            \
                ADD_BIT(m_len);                                             \
            } while (getbit(bb) == 0);                                      \
            m_len += 2;                                                     \
        }                                                                   \
        m_len += (m_off > 0xD00);           /* far matches are longer */    \
        {                                                                   \
            u8* m_pos = dst + olen - m_off;                                 \
            dst[olen++] = *m_pos++;                                         \
            do dst[olen++] = *m_pos++; while (--m_len > 0);                 \
        }                                                                   \
    }                                                                       \
    *dst_len = olen;                                                        \
    return ilen == src_len ? UCL_E_OK                                       \
           : (ilen < src_len ? UCL_E_INPUT_NOT_CONSUMED : UCL_E_INPUT_OVERRUN);

// Decompress src_len bytes at src into dst (control bits read 8 at a time).
// *dst_len gets the output size.
s32 decompress_LZB(u8* src, u32 src_len, u8* dst, u32* dst_len, void* wrkmem) {   // PORT: wrkmem (unused), as decompress.h declares it
#define getbit(bb) getbit_8(bb)
#define M_OFF_HINT()
#define GETBIT_INTO(x) getbit_8_into(x)
#define ADD_BIT(x) ADD_BIT_8_PINNED(x)
    u32 bb = 0;
    NRV2B_DECOMPRESS_BODY
#undef getbit
#undef GETBIT_INTO
#undef ADD_BIT
#undef M_OFF_HINT
}

// Unused: the same, with the control bits read 16 at a time.
s32 LZB_func_2(u8* src, u32 src_len, u8* dst, s32* dst_len) {
#define getbit(bb) getbit_le16(bb)
#define M_OFF_HINT() M_OFF_HINT_ASM()
#define GETBIT_INTO(x) getbit_le16_into(x)
#define ADD_BIT(x) ADD_BIT_8(x)
    u32 bb = 0;
    NRV2B_DECOMPRESS_BODY
#undef getbit
#undef GETBIT_INTO
#undef ADD_BIT
#undef M_OFF_HINT
}

// Unused: the same, with the control bits read 32 at a time.
s32 LZB_func_3(u8* src, u32 src_len, u8* dst, s32* dst_len) {
#define getbit(bb) getbit_le32(bb, bc)
#define M_OFF_HINT()
#define GETBIT_INTO(x) getbit_le32_into(x)
#define ADD_BIT(x) ADD_BIT_32(x)
    u32 bc = 0;   // (declared first to match the original)
    u32 bb = 0;
    NRV2B_DECOMPRESS_BODY
#undef getbit
#undef GETBIT_INTO
#undef ADD_BIT
#undef M_OFF_HINT
}
