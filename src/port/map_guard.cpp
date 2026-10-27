// PORT (stage K11a, B23): map cell checks. See include/port/map_guard.h.

#include "port/map_guard.h"

#include "typedefs.h"
#include "world/borgMaps.h"

namespace {
const mapDataList* Region(int region) {
    switch (region) {
        case 0: return mapDataList_Overworld;
        case 1: return mapDataList_GoblinCamp;
        case 2: return mapDataList_PortSaiid;
        case 3: return mapDataList_Lighthouse;
        case 4: return mapDataList_GwerniaCastle;
        case 5: return mapDataList_GwerniaInteriors;
        case 6: return mapDataList_MiscInteriors;
        case 7: return mapDataList_Erromon;
        case 8: return mapDataList_Terminor;
        case 9: return mapDataList_Barrow;
        case 10: return mapDataList_RoogsCave;
        case 11: return mapDataList_JundarInteriors;
        case 12: return mapDataList_EhudTower;
        case 13: return mapDataList_Ugarit;
        case 14: return mapDataList_Ugarit2;
        case 15: return mapDataList_ChaosIsle;
        case 16: return mapDataList_Battlefeild;
    }
    return nullptr;
}
} // namespace

bool Port_MapCellExists(int region, int x, int y) {
    const mapDataList* list = Region(region);
    if (!list || x < 0 || y < 0 || x >= 22 || y >= 30) return false;
    for (int i = 0; i < 256; i++) {
        const mapDataList& m = list[i];
        if (m.mapShortA == 0 && m.MapShortB == 0) return false;   // the list's end (as WriteMapIndecies reads it)
        if (m.mapShortA == x && m.MapShortB == y) return m.borg5 != 0 && m.borg9 != 0;   // a scene and a map (K11c: a list entry without its scene crashes as a missing one)
    }
    return false;
}

bool Port_MapFirstCell(int region, int* x, int* y) {
    const mapDataList* list = Region(region);
    if (!list) return false;
    for (int i = 0; i < 256; i++) {
        const mapDataList& m = list[i];
        if (m.mapShortA == 0 && m.MapShortB == 0) return false;
        if (m.borg5 != 0 && m.borg9 != 0) {   // the first usable one (K11c: Terminor's first entry has no scene)
            *x = m.mapShortA;
            *y = m.MapShortB;
            return true;
        }
    }
    return false;
}
