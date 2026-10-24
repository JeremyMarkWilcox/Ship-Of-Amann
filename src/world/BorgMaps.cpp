// =============================================================================
// World: the map lists (which Borg files make up each map)
//
// Every map region (overworld, castle, caves...) is a grid of cells. Its
// mapDataList has one entry per cell: the cell's coordinates, its scene and
// collision Borg files, and its terrain type. This file:
//   - picks the sky for a cell's terrain (GetMapTerrain)
//   - fills gLoadedMapIndecies[x][y] from a region's list
//   - finds the data for a cell (GetMapData, GetMapList)
//   - loads a region (LoadMap): cell size, music, minimap, and for the debug
//     menu's "portal" numbers a start cell and position
//
// Used by: the zone engine and the game state changes (new map, combat).
//
// ROM: 0x267D0-0x27720 (Rev 1; splat name borgmaps, split off memorymaker)
// BUILD: borgmaps 267d0
// =============================================================================

#include "globals.h"
#include "include_rom.h"
#include "world/borgMaps.h"
#include "borg/borg9.h"
#include "world/MiniMap.h"
#include "world/world.h"
#include "world/weather.h"
#include "world/sky.h"

#define FILENAME "./src/borgmaps.cpp"

// Set the terrain, and the sky for it, from cell (a, b) of the current map.
void BorgMaps::GetMapTerrain(s16 a, s16 b) {
    for (u16 i = 0; MapDataList_pointer[i].borg5 || MapDataList_pointer[i].borg9; i++) {
        if (MapDataList_pointer[i].mapShortA == a && MapDataList_pointer[i].MapShortB == b) {
            World::SetTerrain(TerrainPointer, MapDataList_pointer[i].terrian);
            u16 sky;
            u16 *skyPicture = &gGlobals.gameVars.weather.skyBgdat;
            *skyPicture = 1;
            gGlobals.sky.Type = SkyTypeOutdoor;
            switch (MapDataList_pointer[i].terrian) {
            case 3:
            case 26:
                *skyPicture = 3;
                break;
            case 10:
                *skyPicture = 4;
                break;
            case 4:
                *skyPicture = 5;
                break;
            case 18:
                *skyPicture = 2;
                break;
            // the rest are indoors: an indoor sky type, and a sky picture
            case 9:
                sky = 8;
                goto indoor;
            case 8:
                sky = 7;
                goto indoor;
            case 6:
            case 11:
            case 13:
            case 14:
            case 15:
            case 16:
                sky = 6;
            indoor:
                *skyPicture = sky;
                gGlobals.sky.Type = 4;
                break;
            }
            return;
        }
    }
    CRASH("GetMapTerrain", "ZoneNotFound");
}

// Clear the table of cell Borg files.
void BorgMaps::ClearMapIndecies() {
    for (s16 x = 0; x < 22; x++) {
        for (s16 y = 0; y < 30; y++) {
            gLoadedMapIndecies[x][y][0] = 0;
            gLoadedMapIndecies[x][y][1] = 0;
            gLoadedMapIndecies[x][y][2] = 0;
        }
    }
}

// Make <list> the current map: fill the table of cell Borg files from it.
void BorgMaps::WriteMapIndecies(mapDataList *list) {
    MapDataList_pointer = list;
    ClearMapIndecies();
    while (true) {
        if (list->mapShortA == 0 && list->MapShortB == 0) return;
        gLoadedMapIndecies[list->mapShortA][list->MapShortB][0] = list->borg5;
        gLoadedMapIndecies[list->mapShortA][list->MapShortB][1] = list->borg9;
        gLoadedMapIndecies[list->mapShortA][list->MapShortB][2] = list->borg5_2;
        list++;
    }
}

// Value number <offset> (0-5) of cell (x, y) in <list>. map is for the error.
u16 BorgMaps::GetMapData(mapDataList *list, u16 x, u16 y, u16 offset, u16 map) {
    for (s16 count = 0;; count++) {
        mapDataList *entry = list + count;
        if (entry->mapShortA == 0 && entry->MapShortB == 0) {
            char buff[256];
            sprintf(buff, "GetMapData()\nData not Found\nC = %d, map = %d, x = %d, y = %d", count, map, x, y);   // PORT: \n escapes (were raw newlines inside the string)
            CRASH(buff, "./src/borgmaps.cpp");
        }
        if (entry->mapShortA == x && entry->MapShortB == y) return ((u16 *)entry)[offset];
    }
}

// The scene Borg file of cell (a, b) of map region <map>.
u16 BorgMaps::GetMapList(s16 map, s16 a, s16 b) {
    switch (map) {
    case 0: return GetMapData(mapDataList_Overworld, a, b, 4, map);
    case 1: return GetMapData(mapDataList_GoblinCamp, a, b, 4, map);
    case 2: return GetMapData(mapDataList_PortSaiid, a, b, 4, map);
    case 3: return GetMapData(mapDataList_Lighthouse, a, b, 4, map);
    case 4: return GetMapData(mapDataList_GwerniaCastle, a, b, 4, map);
    case 5: return GetMapData(mapDataList_GwerniaInteriors, a, b, 4, map);
    case 6: return GetMapData(mapDataList_MiscInteriors, a, b, 4, map);
    case 7: return GetMapData(mapDataList_Erromon, a, b, 4, map);
    case 8: return GetMapData(mapDataList_Terminor, a, b, 4, map);
    case 9: return GetMapData(mapDataList_Barrow, a, b, 4, map);
    case 10: return GetMapData(mapDataList_RoogsCave, a, b, 4, map);
    case 11: return GetMapData(mapDataList_JundarInteriors, a, b, 4, map);
    case 12: return GetMapData(mapDataList_EhudTower, a, b, 4, map);
    case 13: return GetMapData(mapDataList_Ugarit, a, b, 4, map);
    case 14: return GetMapData(mapDataList_Ugarit2, a, b, 4, map);
    case 15: return GetMapData(mapDataList_ChaosIsle, a, b, 4, map);
    case 16: return GetMapData(mapDataList_Battlefeild, a, b, 4, map);
    }
    CRASH("borgmaps.cpp", "Invalid Map!");
    return 0;
}

// If the zone <borg9> is in the 0-ended list <zones>, play music <withExpPak>
// (or <noExpPak> without the Expansion Pak) next. Not on the title screen.
void BorgMaps::SetBGM(u16 *zones, u16 borg9, u16 withExpPak, u16 noExpPak) {
    if (gGlobals.gameVars.gamemodeType != GameMode_Title) {
        u16 zone;
        while ((zone = *zones++)) {
            if (zone == borg9) {
                if (gExpPakFlag) gGlobals.gameVars.Borg12Next = withExpPak;
                else gGlobals.gameVars.Borg12Next = noExpPak;
            }
        }
    }
}

// The zone (scene Borg file) of the current cell.
#define CURRENT_ZONE gLoadedMapIndecies[vars->mapShort1][vars->mapShort2][0]

// Load map region <map>. portal >= 0 (debug menu): start in a fixed cell and
// place; -1: keep the current cell. keepState: only look up the zone (never
// used; see the end). Returns 0.
// (Shape notes for the match: the battle case calls RAND in each branch, so GCC
// merges the shared case tails like the ROM; minimapLoaded is set after the
// loads; the keepState search is an else block before the shared return 0.)
u16 BorgMaps::LoadMap(s16 map, s16 portal, s16 unused, bool keepState) {
    GlobalsSub *vars = &gGlobals.gameVars;
    bool minimapLoaded = false;
    mapDataList *list = NULL;
    u16 cellX = 0;
    u16 cellY = 0;
    bool setCell = false;
    float spawnZ = 0.0f;
    float spawnX = spawnZ;
    if (!keepState) {
        gGlobals.gameVars.Borg12Next = 0xFFFF;
        vars->mapDatA = map;
        vars->mapCellSize.y = 100.0f;
        vars->mapCellSize.x = 100.0f;
    }
    sprintf(gGlobals.text, "map = %d, portal = %d", map, portal);
    switch (map) {
    case MAPA_Overworld: {
        list = mapDataList_Overworld;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            vars->mapCellSize.x = 100.0f;
            vars->mapCellSize.y = 100.0f;
        }
        setCell = true;
        switch (portal) {
        case -1:
            setCell = false;
            break;
        case 0:
            cellX = 9;
            cellY = 8;
            spawnX = 16.0f;
            spawnZ = 62.0f;
            break;
        }
        // music for some zones of the overworld
        u16 zones1[] = {0x10b5, 0x10d1, 0x10d4, 0x10d7, 0x10ee, 0x10f1, 0x10f4, 0x10f8, 0x1118,
                        0x111b, 0x111e, 0x1122, 0x114d, 0};
        STACK_PAD(zones1);
        u16 zones2[] = {0x10dc, 0x10e0, 0x10e3, 0x10fc, 0x10fe, 0x1102, 0x1125, 0x1128, 0x112f,
                        0x1150, 0x1153, 0x1156, 0x1172, 0x117b, 0x117e, 0x1181, 0x1189, 0x1192,
                        0x1195, 0x119b, 0x11a4, 0x11a8, 0};
        STACK_PAD(zones2);
        BorgMaps::SetBGM(zones1, CURRENT_ZONE, 0x62C, 0x62D);
        BorgMaps::SetBGM(zones2, CURRENT_ZONE, BORG12_05ea_Exp, BORG12_05eb_NoExp);
        break;
    }
    case MAPA_GoblinCamp:
        list = mapDataList_GoblinCamp;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        break;
    case MAPA_PortSaiid:
        list = mapDataList_PortSaiid;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        break;
    case MAPA_Lighthouse:
        list = mapDataList_Lighthouse;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        break;
    case MAPA_GwerniaCastle:
        gGlobals.gameVars.Borg12Next = BORG12_GwerniaCastle;
        list = mapDataList_GwerniaCastle;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            gGlobals.minimap.LoadData(minimaps_Gwernia);
            minimapLoaded = true;
        }
        break;
    case MAPA_GwerniaInterior:
        list = mapDataList_GwerniaInteriors;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        break;
    case MAPA_Interior:
        if (!keepState) {
            vars->mapCellSize.y = 500.0f;
            vars->mapCellSize.x = 500.0f;
            BorgMaps::WriteMapIndecies(mapDataList_MiscInteriors);
            gGlobals.minimap.LoadData(MinimapSec_dat_ARRAY_800ee508);
            minimapLoaded = true;
        }
        setCell = true;
        list = mapDataList_MiscInteriors;
        switch (portal) {
        case -1:
            setCell = false;
            break;
        case 0:
            cellX = 5;
            cellY = 3;
            spawnX = 5.9f;
            spawnZ = 3.0f;
            break;
        case 1:
            cellX = 1;
            cellY = 1;
            spawnZ = 5.0f;
            spawnX = spawnZ;
            break;
        }
        break;
    case MAPA_Erromon:
        gGlobals.gameVars.Borg12Next = BORG12_ErromonCaves;
        list = mapDataList_Erromon;
        if (!keepState) {
            vars->mapCellSize.y = 30.0f;
            vars->mapCellSize.x = 30.0f;
            BorgMaps::WriteMapIndecies(list);
            minimapLoaded = true;
            gGlobals.minimap.LoadData(MinimapSec_erromon);
        }
        setCell = true;
        if (portal == -1) setCell = false;
        else if (portal == 0) {
            cellX = 1;
            cellY = 15;
            spawnX = 13.0f;
            spawnZ = 25.0f;
        }
        break;
    case MAPA_Terminor:
        list = mapDataList_Terminor;
        if (!keepState) {
            vars->mapCellSize.y = 200.0f;
            vars->mapCellSize.x = 200.0f;
            BorgMaps::WriteMapIndecies(list);
        }
        break;
    case MAPA_Barrows:
        list = mapDataList_Barrow;
        if (!keepState) {
            vars->mapCellSize.y = 25.0f;
            vars->mapCellSize.x = 25.0f;
            BorgMaps::WriteMapIndecies(list);
            minimapLoaded = true;
            gGlobals.minimap.LoadData(minimap_sec_Barrows);
        }
        setCell = true;
        if (portal == -1) setCell = false;
        else if (portal == 0) {
            cellX = 4;
            cellY = 1;
            spawnZ = 10.0f;
            spawnX = spawnZ;
        }
        else setCell = false;
        break;
    case MAPA_RoogCave:
        list = mapDataList_RoogsCave;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            gGlobals.minimap.LoadData(MinimapSec_dat_ARRAY_800ee55c);
            minimapLoaded = true;
        }
        break;
    case MAPA_JundarInteriors: {
        list = mapDataList_JundarInteriors;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            gGlobals.minimap.LoadData(minimap_sec_mageschool);
            minimapLoaded = true;
        }
        setCell = true;
        switch (portal) {
        case -1:
            setCell = false;
            break;
        case 0:
            cellX = 1;
            cellY = 1;
            spawnX = 16.0f;
            spawnZ = 15.0f;
            break;
        }
        // music for the mage school
        u16 zones[] = {0x188f, 0x149d, 0x14b3, 0x14b6, 0x1523, 0x1537, 0x153e, 0};
        BorgMaps::SetBGM(zones, CURRENT_ZONE, 0x61C, 0x61C);
        break;
    }
    case MAPA_EhudUnder:
        list = mapDataList_EhudTower;
        gGlobals.gameVars.Borg12Next = BORG12_Ehud;
        vars->mapCellSize.y = 1000.0f;
        vars->mapCellSize.x = 1000.0f;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            gGlobals.minimap.LoadData(MinimapSec_ehud);
            minimapLoaded = true;
        }
        setCell = true;
        if (portal == -1) setCell = false;
        else if (portal == 0) {
            cellX = 17;
            cellY = 1;
            spawnZ = 5.0f;
            spawnX = spawnZ;
        }
        break;
    case MAPA_Ugairt:
        list = mapDataList_Ugarit;
        gGlobals.gameVars.Borg12Next = BORG12_Ugairt;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        setCell = true;
        switch (portal) {
        case -1:
            setCell = false;
            break;
        case 0:
            cellX = 13;
            cellY = 5;
            spawnX = 10.0f;
            spawnZ = 82.0f;
            break;
        }
        break;
    case MAPA_Ugairt2:
        list = mapDataList_Ugarit2;
        if (!keepState) {
            BorgMaps::WriteMapIndecies(list);
            gGlobals.minimap.LoadData(MinimapSec_dat_ARRAY_800edf0c);
            minimapLoaded = true;
        }
        break;
    case MAPA_ChaosIsle:
        if (vars->mapShort2 & 2) gGlobals.gameVars.Borg12Next = 0x5D5;
        else gGlobals.gameVars.Borg12Next = 0x5D7;
        list = mapDataList_ChaosIsle;
        if (!keepState) BorgMaps::WriteMapIndecies(list);
        break;
    case MAPA_Battle:
        list = mapDataList_Battlefeild;
        if (!keepState) {
            // a random battle track (more of them with the Expansion Pak)
            if (gExpPakFlag) {
                u16 withExpPak[] = {BORG12_Battle_Exp1, BORG12_Battle_Exp2, BORG12_Battle_Exp3,
                                    BORG12_Battle_Exp4, BORG12_Battle_Exp5};
                gGlobals.gameVars.Borg12Next = withExpPak[RAND.MultiByB(5)];
            }
            else {
                u16 noExpPak[] = {BORG12_Battle_NoExp1, BORG12_Battle_NoExp2, BORG12_Battle_NoExp3,
                                  BORG12_Battle_NoExp4};
                gGlobals.gameVars.Borg12Next = noExpPak[RAND.MultiByB(4)];
            }
            vars->mapCellSize.y = 150.0f;
            vars->mapCellSize.x = 150.0f;
            BorgMaps::WriteMapIndecies(mapDataList_Battlefeild);
        }
        setCell = true;
        if (portal != -1) {
            cellX = mapDataList_Battlefeild[portal].mapShortA;
            cellY = mapDataList_Battlefeild[portal].MapShortB;
            spawnZ = 20.0f;
            spawnX = spawnZ;
        }
        break;
    }

    if (!keepState) {
        if (setCell) {
            vars->mapShort1 = cellX;
            vars->mapShort2 = cellY;
            vars->playerPos2d.x = spawnX;
            vars->playerPos2d.y = spawnZ;
        }
        if (!minimapLoaded && gGlobals.minimap.active) gGlobals.minimap.Free();
        vars->mapShort1Copy = vars->mapShort1;
        vars->mapShort2Copy = vars->mapShort2;
    }
    else {
        // keepState: return the zone of the current (or debug) cell. The retail
        // code reads the list as a list of pointers here (a bug, never reached).
        u16 i = 0;
        if (!setCell) {
            cellX = vars->mapShort1;
            cellY = vars->mapShort2;
        }
        mapDataList **cells = (mapDataList **)list;
        if (cells[0]->mapShortA) {
            do {
                mapDataList *cell = cells[i++];
                if (cell->mapShortA == cellX && cell->MapShortB == cellY) return cell->borg9;
            } while (cells[i]->mapShortA);
        }
        CRASH("borgmaps.cpp", "Couldn't find a zone to load!!!!!");
    }
    return 0;
}
