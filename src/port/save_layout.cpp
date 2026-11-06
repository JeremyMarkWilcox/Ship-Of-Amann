// PORT (stage K1, B01): the save's layout version. See include/port/save_layout.h.

#include "port/save_layout.h"

#include <cstddef>
#include "save/savefiles.h"
#include "engine/memaker.h"
#include "port/port_log.h"
#include <chrono>

static_assert(offsetof(SaveDatStruct, unk0x20) == 0x20 && offsetof(MemoryMakerStruct, unk0x20) == 0x20,
              "the layout byte sits at 0x20 in both records");

u8 gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;

u32 Port_SaveBitsStatOther() {
    return gPortSaveLayout == PORT_SAVE_LAYOUT_N64 ? 5 : 6;
}

void Port_SaveLayoutBegin(void* record) {
    ((u8*)record)[0x20] = PORT_SAVE_LAYOUT_NEWEST;
    gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;
}

u8 Port_SaveLayoutRead(const void* record) {
    u8 v = ((const u8*)record)[0x20];
    if (v == PORT_SAVE_LAYOUT_N64) {
        Port_Log("save: the N64's layout (5-bit stats); read as such");
        gPortSaveLayout = PORT_SAVE_LAYOUT_N64;
    } else if (v == PORT_SAVE_LAYOUT_K1) {
        Port_Log("save: layout version 1 (no settings in it; N10)");
        gPortSaveLayout = PORT_SAVE_LAYOUT_K1;
    } else if (v == PORT_SAVE_LAYOUT_N10) {   // U29
        Port_Log("save: layout version 2 (no wind or spell order in it; U29)");
        gPortSaveLayout = PORT_SAVE_LAYOUT_N10;
    } else {
        if (v > PORT_SAVE_LAYOUT_NEWEST) Port_Log("save: layout version %u is newer than this build knows (%u): read as %u", v, PORT_SAVE_LAYOUT_NEWEST, PORT_SAVE_LAYOUT_NEWEST);
        gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;
    }
    return v;
}

void Port_SaveLayoutEnd() {
    gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;
}

void Port_SaveStampWrite(void* record) {
    u64 ms = (u64)std::chrono::duration_cast<std::chrono::milliseconds>(
                 std::chrono::system_clock::now().time_since_epoch()).count();
    static u64 last = 0;   // (two saves in one millisecond still come out in order)
    if (ms <= last) ms = last + 1;
    last = ms;
    for (int i = 0; i < 8; i++) ((u8*)record)[0x21 + i] = (u8)(ms >> (8 * i));
}

u64 Port_SaveStampRead(const void* record) {
    u64 ms = 0;
    for (int i = 0; i < 8; i++) ms |= (u64)((const u8*)record)[0x21 + i] << (8 * i);
    return ms;
}
