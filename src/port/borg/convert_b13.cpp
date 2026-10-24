// PORT (A3 D11): Borg type 13, dialogue scripts (docs/formats/borg13-dialogue.md).
//
// N64 file (offsets from the start of the data): a 24-byte Borg13Data (u32 commands_pointer, actors, text offsets;
// u16 ID, flag, baseTextSize; u8 CmdCount, ActorCount, start_func, libraryType; 2 bytes of padding), then
// CmdCount script lines (borg13command, 0x38 bytes), ActorCount actors (4 x u16), and the text (baseTextSize bytes),
// padded to 8. In the ROM the three parts follow each other directly after the header.
// PC data: the 40-byte Borg13Data, then the rest of the file with its numbers swapped: in each script line the four
// commands' val (u16) and unk4 (u32), text_marker (s16), minValue, maxValue (u16) and unk34 (u32); every actor's
// four u16. The text is plain bytes (each line's text is `text + text_marker`). The offsets move by 16.

#include <cstdio>
#include <cstring>
#include "borg/borg13.h"
#include "port/borg/converters.h"
#include "port/rom_records.h"

namespace {

constexpr size_t kN64Header = 24;
constexpr size_t kMove = sizeof(Borg13Data) - kN64Header;   // 16 on PC
static_assert(sizeof(borg13command) == 0x38 && sizeof(Borg13Op) == 8, "a script line is 0x38 bytes, as in the ROM");

struct Parts {
    u32 commands, actors, text;
    u32 cmdCount, actorCount, textSize;
};

bool Read(const u8* n64, size_t n64Size, Parts* p, char* why, size_t whyLen) {
    if (n64Size < kN64Header) {
        snprintf(why, whyLen, "%zu bytes (shorter than the 24-byte header)", n64Size);
        return false;
    }
    p->commands = Port_ReadBe32(n64);
    p->actors = Port_ReadBe32(n64 + 4);
    p->text = Port_ReadBe32(n64 + 8);
    p->textSize = Port_ReadBe16(n64 + 0x10);
    p->cmdCount = n64[0x12];
    p->actorCount = n64[0x13];
    if (p->commands < kN64Header || (u64)p->commands + (u64)p->cmdCount * sizeof(borg13command) > n64Size) {
        snprintf(why, whyLen, "its %u script lines at 0x%X don't fit", p->cmdCount, p->commands);
        return false;
    }
    if (p->actors < kN64Header || (u64)p->actors + 8ull * p->actorCount > n64Size) {
        snprintf(why, whyLen, "its %u actors at 0x%X don't fit", p->actorCount, p->actors);
        return false;
    }
    if (p->text < kN64Header || (u64)p->text + p->textSize > n64Size) {
        snprintf(why, whyLen, "its %u bytes of text at 0x%X don't fit", p->textSize, p->text);
        return false;
    }
    for (u32 i = 0; i < p->cmdCount; i++) {
        s16 marker = (s16)Port_ReadBe16(n64 + p->commands + i * sizeof(borg13command) + 0x20);
        if (marker < 0 || (u32)marker >= p->textSize) {
            snprintf(why, whyLen, "script line %u's text at %d is outside the %u bytes of text", i, marker, p->textSize);
            return false;
        }
    }
    return true;
}

size_t PcSize(const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Parts p;
    return Read(n64, n64Size, &p, why, whyLen) ? sizeof(Borg13Data) + (n64Size - kN64Header) : 0;
}

bool Convert(u8* out, size_t outSize, const u8* n64, size_t n64Size, char* why, size_t whyLen) {
    Parts p;
    if (!Read(n64, n64Size, &p, why, whyLen) || sizeof(Borg13Data) + (n64Size - kN64Header) != outSize) return false;
    Borg13Data* d = (Borg13Data*)out;
    // offsets from the start of the data (borg13_func_a adds the data's address)
    d->commands_pointer = (borg13command*)(uintptr_t)(p.commands + kMove);
    d->actors = (u16(*)[4])(uintptr_t)(p.actors + kMove);
    d->text = (char*)(uintptr_t)(p.text + kMove);
    d->ID = Port_ReadBe16(n64 + 0x0C);
    d->flag = Port_ReadBe16(n64 + 0x0E);
    d->baseTextSize = (u16)p.textSize;
    d->CmdCount = n64[0x12];
    d->ActorCount = n64[0x13];
    d->start_func = n64[0x14];
    d->libraryType = n64[0x15];
    memcpy(d->pad, n64 + 0x16, 2);
    memcpy(out + sizeof(Borg13Data), n64 + kN64Header, n64Size - kN64Header);

    borg13command* lines = (borg13command*)(out + p.commands + kMove);
    for (u32 i = 0; i < p.cmdCount; i++) {
        borg13command& c = lines[i];
        for (Borg13Op& op : c.ops) {
            op.val = Port_Swap16(op.val);
            op.unk4 = Port_Swap32(op.unk4);
        }
        c.text_marker = (s16)Port_Swap16((u16)c.text_marker);
        c.minValue = Port_Swap16(c.minValue);
        c.maxValue = Port_Swap16(c.maxValue);
        c.unk34 = Port_Swap32(c.unk34);
    }
    Port_Swap16Array((u16*)(out + p.actors + kMove), 4u * p.actorCount);
    return true;
}

} // namespace

const PortBorgConverter kBorg13Converter = { "dialogue", PcSize, Convert };
