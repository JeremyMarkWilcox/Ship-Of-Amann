// PORT (A3 D5): conversion of the records the game copies straight from the ROM (see port/rom_records.h).

#include "port/rom_records.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "engine/crash.h"
#include "game/eventFlag.h"
#include "gameclasses/PlayerData.h"

static_assert((char)-1 > 0, "the game must be built with unsigned char (/J or -funsigned-char), as on the N64");

void Port_Swap16Array(u16* values, size_t count) {
    for (size_t i = 0; i < count; i++) values[i] = Port_Swap16(values[i]);
}

u16 Port_ReadBe16(const u8* p) {
    return (u16)(p[0] << 8 | p[1]);
}

u32 Port_ReadBe32(const u8* p) {
    return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3];
}

namespace {

[[noreturn]] void Fail(const char* table, const char* what, unsigned long value) {
    char cause[160];
    snprintf(cause, sizeof cause, "%s in the ROM has an unexpected shape: %s (0x%lX)", table, what, value);
    CRASH("port/rom_records.cpp", cause);
    abort();   // CRASH does not return (the check mode's handler throws)
}

// An offset from the start of the N64 table, past its header of `n64Header` bytes, to the same place in the
// PC struct, whose arrays start at `pcHeader`. The arrays after the header have the same layout on both
// (they hold only u8 and u16), so only the header's size differs.
uintptr_t MoveOffset(const char* table, u32 n64Offset, size_t n64Header, size_t pcHeader, size_t n64Size) {
    if (n64Offset < n64Header || n64Offset >= n64Size) Fail(table, "an offset outside the table", n64Offset);
    return n64Offset - n64Header + pcHeader;
}

} // namespace

// ---- the event flag table ----
//
// N64 header (0x20 bytes): u16 flagTotal, flagCountB, bitFlags, flag; u32 States_pointer, other_pointer,
// sortedPairs (offsets from the table's start); u32 unk14[2]; s32 g. Then the arrays: Struct_State
// states[5001], otherStates[626] (each u16 shortA, shortB, then 4 bytes), u16 unklist[1372].

void Port_ConvertGameStateFunnel(GameStateFunnel* out, const u8* n64, size_t size) {
    static const char* kTable = "the event flag table (gamestatefunnel)";
    const size_t n64Header = 0x20;
    const size_t pcHeader = offsetof(GameStateFunnel, states);
    const size_t arrays = offsetof(GameStateFunnel, unklist) + sizeof(out->unklist) - pcHeader;   // (not sizeof: tail padding)
    static_assert(sizeof(Struct_State) == 8, "Struct_State must match the ROM's 8-byte record");
    static_assert(offsetof(GameStateFunnel, unklist) - offsetof(GameStateFunnel, states) ==
                      (5001 + 626) * sizeof(Struct_State),
                  "the event flag arrays must follow each other as in the ROM");
    if (size != n64Header + arrays) Fail(kTable, "its size", size);

    memset(out, 0, sizeof *out);
    out->flagTotal = Port_ReadBe16(n64 + 0x0);
    out->flagCountB = Port_ReadBe16(n64 + 0x2);
    out->bitFlags = Port_ReadBe16(n64 + 0x4);
    out->flag = Port_ReadBe16(n64 + 0x6);
    u32 states = Port_ReadBe32(n64 + 0x8);
    u32 other = Port_ReadBe32(n64 + 0xC);
    u32 sorted = Port_ReadBe32(n64 + 0x10);
    out->unk14[0] = Port_ReadBe32(n64 + 0x14);
    out->unk14[1] = Port_ReadBe32(n64 + 0x18);
    out->g = (int)Port_ReadBe32(n64 + 0x1C);
    if (sorted != 0) Fail(kTable, "sortedPairs is set (the port expects it blank)", sorted);
    // offsets, as on the N64 (setGSF_pointers adds the table's address)
    out->States_pointer = (Struct_State*)MoveOffset(kTable, states, n64Header, pcHeader, size);
    out->other_pointer = (u16*)MoveOffset(kTable, other, n64Header, pcHeader, size);

    // the arrays: copy, then swap the u16 fields
    memcpy(out->states, n64 + n64Header, arrays);
    for (Struct_State& s : out->states) {
        s.shortA = Port_Swap16(s.shortA);
        s.shortB = Port_Swap16(s.shortB);
    }
    for (Struct_State& s : out->otherStates) {
        s.shortA = Port_Swap16(s.shortA);
        s.shortB = Port_Swap16(s.shortB);
    }
    Port_Swap16Array(out->unklist, sizeof out->unklist / sizeof out->unklist[0]);
}

// ---- the audio key table ----
//
// N64 header (0x18 bytes): u32 a, b, c (offsets from the table's start); u16 aLen, bLen, cLen; u16 unk[3].
// Then audiokeyEntryA d[220] (4 x u16), audioKeyEntryB e[276] (u16 frame, then 6 bytes), u16 f[560], u8 unk2[8].

void Port_ConvertAudiokey(audiokey_struct* out, const u8* n64, size_t size) {
    static const char* kTable = "the audio key table (audiokey)";
    const size_t n64Header = 0x18;
    const size_t pcHeader = offsetof(audiokey_struct, d);
    const size_t arrays = offsetof(audiokey_struct, unk2) + sizeof(out->unk2) - pcHeader;   // (not sizeof: tail padding)
    static_assert(sizeof(audiokeyEntryA) == 8 && sizeof(audioKeyEntryB) == 8,
                  "the audio key entries must match the ROM's 8-byte records");
    static_assert(offsetof(audiokey_struct, unk2) - offsetof(audiokey_struct, d) == 220 * 8 + 276 * 8 + 560 * 2,
                  "the audio key arrays must follow each other as in the ROM");
    if (size != n64Header + arrays) Fail(kTable, "its size", size);

    memset(out, 0, sizeof *out);
    out->a = (audiokeyEntryA*)MoveOffset(kTable, Port_ReadBe32(n64 + 0x0), n64Header, pcHeader, size);
    out->b = (audioKeyEntryB*)MoveOffset(kTable, Port_ReadBe32(n64 + 0x4), n64Header, pcHeader, size);
    out->c = (u16*)MoveOffset(kTable, Port_ReadBe32(n64 + 0x8), n64Header, pcHeader, size);
    out->aLen = Port_ReadBe16(n64 + 0xC);
    out->bLen = Port_ReadBe16(n64 + 0xE);
    out->cLen = Port_ReadBe16(n64 + 0x10);
    for (int i = 0; i < 3; i++) out->unk[i] = Port_ReadBe16(n64 + 0x12 + 2 * i);

    memcpy(out->d, n64 + n64Header, arrays);
    for (audiokeyEntryA& e : out->d) {
        e.footsteps = Port_Swap16(e.footsteps);
        e.count = Port_Swap16(e.count);
        e.first = Port_Swap16(e.first);
        e.unk6 = Port_Swap16(e.unk6);
    }
    for (audioKeyEntryB& e : out->e) e.frame = Port_Swap16(e.frame);
    Port_Swap16Array(out->f, sizeof out->f / sizeof out->f[0]);
}
