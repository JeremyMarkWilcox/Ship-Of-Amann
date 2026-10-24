// PORT: the save file's byte order (stage A4 M7). See include/port/save_order.h.

#include "port/save_order.h"

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include "typedefs.h"
#include "lib/CRC.h"
#include "save/savefiles.h"
#include "world/voxelChart.h"

namespace {

// The save's layout is the N64's (no pointers in it): check it, since the file must be the N64's bytes.
static_assert(sizeof(SaveDatStruct) == 7168, "a save is 28 Controller Pak pages");
static_assert(offsetof(SaveDatStruct, mapDat) == 0x40 && offsetof(SaveDatStruct, flags) == 0x80 &&
                  offsetof(SaveDatStruct, screenshot) == 0x300 && offsetof(SaveDatStruct, minimap) == 0x1300 &&
                  offsetof(SaveDatStruct, gameState) == 0x1340 && offsetof(SaveDatStruct, voxelChart) == 0x1B00,
              "the parts of a save are where the N64 has them");
static_assert(sizeof(SavePartyHeader) == 0x20 && sizeof(mapFloatDat) == 0x2C, "header and map position as on the N64");
static_assert(sizeof(VoxelChartEntry) == 12 && offsetof(VoxelChartEntry, savedInt) == 8,
              "a voxel chart entry as on the N64");
// The voxel chart part: the index, the 19 indices, the 19 entries, then (last 4 bytes) the checksum.
constexpr size_t kChartEntries = 1 + VCHARTCOUNT;
static_assert(kChartEntries + VCHARTCOUNT * sizeof(VoxelChartEntry) <= 256 - 4, "the chart leaves room for the checksum");

void Swap16(void* p) {
    u8* b = (u8*)p;
    u8 t = b[0];
    b[0] = b[1];
    b[1] = t;
}
void Swap32(void* p) {
    u8* b = (u8*)p;
    u8 t = b[0];
    b[0] = b[3];
    b[3] = t;
    t = b[1];
    b[1] = b[2];
    b[2] = t;
}

} // namespace

void Port_SaveSwapOrder(SaveDatStruct* save) {
    SavePartyHeader* h = &save->headerDat;
    Swap32(&h->time);
    for (ItemID& id : h->party) Swap16(&id);
    mapFloatDat* m = &save->mapDat;
    for (float* f : {&m->playerVec3.x, &m->playerVec3.y, &m->playerVec3.z, &m->playerVec2.x, &m->playerVec2.y,
                     &m->cameraVec3.x, &m->cameraVec3.y, &m->cameraVec3.z})
        Swap32(f);
    for (void* s : {(void*)&m->MapShort1, (void*)&m->MapShort2, (void*)&m->mapDatA, (void*)&m->mapDatB,
                    (void*)&m->mapDatC, (void*)&m->unk0x2a})
        Swap16(s);
    u8* chart = save->voxelChart + kChartEntries;   // (byte offsets: the entries aren't aligned in the save)
    for (int i = 0; i < VCHARTCOUNT; i++, chart += sizeof(VoxelChartEntry)) {
        Swap16(chart + offsetof(VoxelChartEntry, id));
        Swap32(chart + offsetof(VoxelChartEntry, savedInt));
    }
    Swap32(save->voxelChart + 256 - 4);   // the checksum
}

void Port_SaveSetChecksum(SaveDatStruct* save) {
    static SaveDatStruct n64;   // (7 KB: kept off the stack)
    n64 = *save;
    Port_SaveSwapOrder(&n64);
    CRC::SetChecksum(&n64, sizeof(n64));   // stored big-endian in the N64 form
    memcpy(save->voxelChart + 256 - 4, n64.voxelChart + 256 - 4, 4);
    Swap32(save->voxelChart + 256 - 4);    // native in memory, like the save's other numbers
}

bool Port_SaveVerifyChecksum(const SaveDatStruct* save) {
    static SaveDatStruct n64;
    n64 = *save;
    Port_SaveSwapOrder(&n64);
    return CRC::VerifyChecksum(&n64, sizeof(n64));
}
