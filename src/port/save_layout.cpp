// PORT (stage K1, B01): the save's layout version. See include/port/save_layout.h.

#include "port/save_layout.h"

#include <cstddef>
#include "save/savefiles.h"
#include "engine/memaker.h"
#include "port/port_log.h"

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
    } else {
        if (v > PORT_SAVE_LAYOUT_NEWEST) Port_Log("save: layout version %u is newer than this build knows (%u): read as %u", v, PORT_SAVE_LAYOUT_NEWEST, PORT_SAVE_LAYOUT_NEWEST);
        gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;
    }
    return v;
}

void Port_SaveLayoutEnd() {
    gPortSaveLayout = PORT_SAVE_LAYOUT_NEWEST;
}
